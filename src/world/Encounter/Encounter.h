#pragma once

#include <memory>
#include <set>
#include <stack>

#include <Actor/BNpc.h>
#include "ForwardsEncounter.h"

#include <Logging/Logger.h>

#include <Territory/InstanceContent.h>

#include <nlohmann/json.hpp>

namespace Sapphire::World::Encounter
{
  enum class EncounterStatus
  {
    UNINITIALIZED,
    IDLE,
    ACTIVE,
    FAIL,
    SUCCESS
  };

  enum class EncounterShape
  {
    BOX,
    CYLINDER,
    POLYGON
  };

  enum class EncounterLogMessage : uint32_t
  {
    WillBeSealed = 2012,
    IsSealed = 2013,
    IsNoLongerSealed = 2014
  };

  enum class EncounterEntityRemoveFlag : uint8_t
  {
    None      = 0x00,
    OnFail    = 0x01,
    OnSuccess = 0x02,
  };

  enum class EncounterBNpcCompletionRole : uint8_t
  {
    None,
    Required
  };

  enum class EncounterCompletionCondition : uint8_t
  {
    AllRequiredParticipantsDefeated
  };

  struct EncounterEObj
  {
    std::string name;
    uint32_t baseId;
    uint32_t boundInstanceId;
    uint32_t instanceId;
    uint8_t state;
    Common::Vector3 pos;
    float scale;
    float rotation;
    uint8_t permissionInvisibility;
    uint32_t animation{ 0 };
    bool collisionDefaultEnabled;
    EncounterEntityRemoveFlag entityRemoveFlag;
  };

  struct EncounterBNpc
  {
    uint32_t layoutId;
    uint32_t hp;
    Common::BNpcType type;
    uint32_t flags;
    EncounterBNpcCompletionRole completionRole;
  };

  struct EncounterDefinition
  {
    std::string key;
    std::string timeline;

    // for BOX shape, this would be m_position = min, m_position2 = max
    // for CYLINDER m_position = center, m_position2.x radius, position2.y height
    Common::Vector3 position;
    Common::Vector3 position2;

    std::vector< EncounterBNpc > participants;
    EncounterCompletionCondition completionCondition;

    EncounterShape shape;
    std::string shapeFileName;

    std::vector< EncounterEObj > entrances;
    std::vector< EncounterEObj > exits;
    std::vector< EncounterEObj > onInitEObjList;
    std::vector< EncounterEObj > onSuccessEObjList;

    uint64_t duration{ 0 };// todo: implement this
    uint32_t placeName{ 0 };

    // todo: all FATEs need bgm handling too, currently only instances are handled
    uint16_t bgmOnEnterRange{ 0 };         // todo: (FATE) implement this in onEnterRange, FATEs change bgm for player on entering
    uint16_t bgmOnExitRangeTeri{ 0 };      // todo: (FATE) implement this in onExitRange
    uint16_t bgmOnExitRangeTeriCombat{ 0 };// todo: (FATE) implement this in onExitRange

    uint16_t bgmInCombat{ 0 };// bgm when encounter is active

    uint16_t bgmToRestore{ 0 };      // default teri bgm, set when encounter has failed
    uint16_t bgmToRestoreCombat{ 0 };// default teri combat bgm, set when encounter has failed

    uint16_t bgmOnFinishTeri{ 0 };      // new teri bgm after encounter success
    uint16_t bgmOnFinishTeriCombat{ 0 };// new teri bgm in combat after encounter success // todo: implement this, sastasha uses different combat bgm for trash after first boss

    bool hasLockout{ false };
  };

  class Encounter : public std::enable_shared_from_this< Encounter >
  {
  public:
    struct Point2D
    {
      float x{ 0.f };
      float z{ 0.f };
    };

    struct Polygon
    {
      std::vector< Point2D > points;
      Common::Vector3 anchor;
      float minY{ 0.f };
      float maxY{ 0.f };
    };

    Encounter( TerritoryPtr pInstance,
               Event::DirectorPtr pDirector,
               const EncounterDefinition& definition );

    virtual ~Encounter();

    uint32_t getId() const;

    void init();

    void setDefinition( const EncounterDefinition& definition );

    virtual void start();

    virtual void update( uint64_t currTime );

    void reset();

    void removeBNpcs( bool removeBoss = false );

    uint64_t getStartTime() const;

    void setStartTime( uint64_t startTime );

    EncounterStatus getStatus() const;

    void setStatus( EncounterStatus status );

    void addBNpc( Entity::BNpcPtr pBNpc, bool bind = false );

    Entity::BNpcPtr getBNpc( uint32_t layoutId ) const;

    void removeBNpc( uint32_t layoutId );

    void addPlayer( Entity::PlayerPtr pPlayer, bool bind = false );

    void removePlayer( Entity::PlayerPtr pPlayer );

    void removePlayers();

    const std::set< Entity::PlayerPtr >& getPlayers() const;

    const std::set< Entity::PlayerPtr >& getPlayersInside() const;

    const std::set< Entity::GameObjectPtr >& getActorsInside() const;

    TerritoryPtr getTeriPtr();

    Event::DirectorPtr getDirector();

    uint64_t getLockoutTime() const;

    bool isLocked() const;

    virtual void onEnterRange( Entity::GameObjectPtr pActor );

    virtual void onExitRange( Entity::GameObjectPtr pActor );

    virtual void onChangeStatus( EncounterStatus oldStatus, EncounterStatus newStatus );

    virtual void onLockout();

    void setEntranceEObjLocked( bool locked );

    void setExitEObjLocked( bool locked );

    bool isPositionInside( const Common::Vector3& pos ) const;

    //void addEObj( Entity::EventObjectPtr pEObj );
    Entity::EventObjectPtr getEObjByBaseId( uint32_t baseId ) const;
    Entity::EventObjectPtr getEObjByName( const std::string& name ) const;
    void removeEObj( Entity::EventObjectPtr pEObj );
    void removeEObjs();

    bool canBindActors() const;
    void bindActor( Entity::GameObjectPtr pActor );
    void unbindActor( Entity::GameObjectPtr pActor );
    void unbindActors();
    bool isActorBound( Entity::GameObjectPtr pActor ) const;

    bool callMechanic( const std::string& instanceName, const std::string& func, nlohmann::json& args );

    void setPos( const Common::Vector3& pos );
    Common::Vector3 getPos() const;

    // use to hotswap timeline packs while preserving the encounter
    void setTimelinePack( const std::string& path );
    void setTimelinePack( TimelinePackPtr pTimelinePack );

    TimelinePackPtr getTimelinePack();

  protected:

    bool loadEncounterShape( const std::string& path );

    virtual void handleInRangeActors( const std::set< Entity::GameObjectPtr >& inRange );

    uint32_t m_id{ 0 };
    uint64_t m_startTime{ 0 };
    uint64_t m_duration{ 0 }; // 0 for unlimited duration
    uint64_t m_lastTick{ 0 };
    uint64_t m_lastRangeTick{ 0 };
    uint64_t m_lockoutTime{ 0 };
    uint64_t m_failTime{ 0 };
    uint64_t m_finishTime{ 0 };
    uint32_t m_placeName{ 0 };

    Common::Vector3 m_position;
    Polygon m_hull;

    // <name, pEObj >
    std::map< std::string, Entity::EventObjectPtr > m_eobjs;
    std::map< std::string, Entity::EventObjectPtr > m_entranceEObjs;
    std::map< std::string, Entity::EventObjectPtr > m_exitEObjs;
    std::map< std::string, EncounterEObj > m_setupEObjs;

    std::set< Entity::GameObjectPtr > m_actorsInside;
    std::set< Entity::GameObjectPtr > m_boundActors;
    std::set< Entity::PlayerPtr > m_playersInside;
    std::set< Entity::PlayerPtr > m_playerList;
    std::unordered_map< uint32_t, Entity::BNpcPtr > m_bnpcs;
    std::unordered_map< uint32_t, Entity::BNpcPtr > m_bossBnpcs;
    EncounterStatus m_status{ EncounterStatus::IDLE };
    Event::DirectorPtr m_pDirector;
    TerritoryPtr m_pTeri;
    std::shared_ptr< TimelinePack > m_pTimeline;

    EncounterDefinition m_definition;

  };


}
