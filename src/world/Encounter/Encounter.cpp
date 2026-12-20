#include "Encounter.h"

#include "TimelinePack.h"
#include "Actor/BNpc.h"
#include "Actor/EventObject.h"
#include "Actor/GameObject.h"
#include "Actor/Player.h"

#include "AI/Controller/Controller.h"

#include "Logging/Logger.h"

#include "Manager/PlayerMgr.h"

#include "Util/UtilMath.h"
#include "Util/Util.h"

#include <nlohmann/json.hpp>
#include <spdlog/fmt/fmt.h>

#include <string>
#include <fstream>
#include <filesystem>

namespace Sapphire::World::Encounter
{
  Encounter::Encounter( TerritoryPtr pInstance, Event::DirectorPtr pDirector,
                        const EncounterDefinition& definition ) :
    m_pTeri( pInstance ),
    m_pDirector( pDirector ),
    m_status( EncounterStatus::UNINITIALIZED )
  {
    m_position = definition.position;
    m_definition = definition;
    m_id = m_pTeri->getNextEncounterId();
  }

  Encounter::~Encounter()
  {
    unbindActors();
    removeBNpcs( true );
    removePlayers();
    removeEObjs();
  }

  uint32_t Encounter::getId() const
  {
    return m_id;
  }

  void Encounter::init()
  {
    m_pTimeline = TimelinePack::createTimelinePack( m_definition.timeline );
    m_pTimeline->setEncounter( shared_from_this() );
    m_status = EncounterStatus::IDLE;
    m_startTime = 0;
    m_duration = m_definition.duration;
    m_position = m_definition.position;
    m_lastTick = 0;
    m_lockoutTime = 0;
    m_failTime = 0;
    m_finishTime = 0;
    m_placeName = m_definition.placeName;
    m_lastRangeTick = 0;

    if( !m_definition.shapeFileName.empty() )
    {
      if( !loadEncounterShape( m_definition.shapeFileName ) )
      {
        Logger::error( "Encounter::init failed to load encounter shape at {}", m_definition.shapeFileName );
        return;
      }
    }

    // todo: probably add invisible untargetable BNpc for FATEs?
    for( const auto& actor : m_definition.participants )
    {
      auto pBNpc = m_pTeri->getActiveBNpcByLayoutId( actor.layoutId );
      if( !pBNpc )
        pBNpc = m_pTeri->createBNpcFromLayoutId( actor.layoutId, actor.hp, actor.type );

      pBNpc->resetFlags( actor.flags );
      pBNpc->init();
      addBNpc( pBNpc );
    }

    for( const auto& eobj : m_definition.onInitEObjList )
    {
      auto pEObj = m_pTeri->getEObjByName( eobj.name );

      if( !pEObj )
      {
        pEObj = m_pTeri->addEObj( eobj.name, eobj.baseId, eobj.boundInstanceId, eobj.instanceId, eobj.state,
                                  eobj.pos, eobj.scale, eobj.rotation, eobj.permissionInvisibility );
      }

      if( pEObj )
      {
        pEObj->setPos( eobj.pos );
        pEObj->setRot( eobj.rotation );
        pEObj->setScale( eobj.scale );
        pEObj->setState( eobj.state );
        pEObj->setPermissionInvisibility( eobj.permissionInvisibility );
        pEObj->setCollisionEnabled( eobj.collisionDefaultEnabled );
        pEObj->setAnimation( eobj.animation );

        m_eobjs.emplace( pEObj->getName(), pEObj );
        m_setupEObjs.emplace( pEObj->getName(), eobj );
      }
    }

    // setup entrance eobjs
    for( const auto& entrance : m_definition.entrances )
    {
      auto pEObj = m_pTeri->getEObjByName( entrance.name );

      if( !pEObj )
      {
        pEObj = m_pTeri->addEObj( entrance.name, entrance.baseId, entrance.boundInstanceId, entrance.instanceId, entrance.state,
                                  entrance.pos, entrance.scale, entrance.rotation, entrance.permissionInvisibility );
      }

      if( pEObj )
      {
        pEObj->setPos( entrance.pos );
        pEObj->setRot( entrance.rotation );
        pEObj->setScale( entrance.scale );
        pEObj->setState( entrance.state );
        pEObj->setPermissionInvisibility( entrance.permissionInvisibility );
        pEObj->setCollisionEnabled( entrance.collisionDefaultEnabled );
        pEObj->setAnimation( entrance.animation );

        m_setupEObjs.emplace( pEObj->getName(), entrance );
        m_entranceEObjs.emplace( pEObj->getName(), pEObj );
        m_eobjs.emplace( pEObj->getName(), pEObj );
      }
    }

    // setup exit eobjs
    for( const auto& exit : m_definition.exits )
    {
      auto pEObj = m_pTeri->getEObjByName( exit.name );

      if( !pEObj )
      {
        pEObj = m_pTeri->addEObj( exit.name, exit.baseId, exit.boundInstanceId, exit.instanceId, exit.state,
                                  exit.pos, exit.scale, exit.rotation, exit.permissionInvisibility );
      }

      if( pEObj )
      {
        pEObj->setPos( exit.pos );
        pEObj->setRot( exit.rotation );
        pEObj->setScale( exit.scale );
        pEObj->setState( exit.state );
        pEObj->setPermissionInvisibility( exit.permissionInvisibility );
        pEObj->setCollisionEnabled( exit.collisionDefaultEnabled );
        pEObj->setAnimation( exit.animation );

        m_setupEObjs.emplace( pEObj->getName(), exit );
        m_exitEObjs.emplace( pEObj->getName(), pEObj );
        m_eobjs.emplace( pEObj->getName(), pEObj );
      }
    }
  }

  void Encounter::setDefinition( const EncounterDefinition& definition )
  {
    m_definition = definition;
  }

  void Encounter::start()
  {
    setStatus( EncounterStatus::ACTIVE );
  }

  void Encounter::update( uint64_t currTime )
  {
    auto elapsed = currTime - m_startTime;
    auto dt = currTime - m_lastTick;
    auto dtRange = currTime - m_lastRangeTick;

    if( m_status == EncounterStatus::UNINITIALIZED )
      return;

    if( dtRange >= 1000 )
    {
      if( m_definition.shape == EncounterShape::CYLINDER )
      {
        // todo: this is hacky, ideally we'd have an actor at m_position coords 
        auto pCell = m_pTeri->getCellByCoords( m_position.x, m_position.z );
        std::set< Entity::GameObjectPtr > inRange;

        if( pCell && pCell->getActorCount() > 0 )
          inRange = ( *pCell->begin() )->getInRangeActors( true );

        handleInRangeActors( inRange );
      }
      else if( m_definition.shape == EncounterShape::BOX )
      {
        auto min = m_definition.position;
        auto max = m_definition.position2;

        // find centre of arena
        auto pos = ( min + max ) / 2.f ;
        auto pCell = m_pTeri->getCellByCoords( pos.x, pos.z );
        std::set< Entity::GameObjectPtr > inRange;

        // todo: this is hacky, ideally we'd have an actor at m_position coords 
        if( pCell && pCell->getActorCount() > 0 )
          inRange = ( *pCell->begin() )->getInRangeActors( true );

        handleInRangeActors( inRange );
      }
      else if( m_definition.shape == EncounterShape::POLYGON )
      {
        // use the anchor as centre of polygon
        // todo: what do we do if an arena spans > 80 units?
        const auto& pos = m_hull.anchor;

        auto pCell = m_pTeri->getCellByCoords( pos.x, pos.z );
        std::set< Entity::GameObjectPtr > inRange;

        if( pCell && pCell->getActorCount() > 0 )
          inRange = ( *pCell->begin() )->getInRangeActors( true );

        handleInRangeActors( inRange );
      }
    }

    if( m_pTimeline )
      m_pTimeline->update( currTime );
    else
      Logger::warn( "Encounter {} does not have Timeline", m_definition.key );

    // remove any players that have left the zone
    {
      std::set< Entity::PlayerPtr > toRemove;

      for( auto& pPlayer : m_playersInside )
        if( pPlayer->getTerritoryId() != m_pTeri->getGuId() )
          toRemove.emplace( pPlayer );

      for( auto& pPlayer : toRemove )
        removePlayer( pPlayer );
    }

    // reset if no players remaining
    if( m_status == EncounterStatus::ACTIVE && ( m_playerList.empty() && m_playersInside.empty() ) )
      setStatus( EncounterStatus::IDLE );

    if( m_status == EncounterStatus::ACTIVE && m_definition.hasLockout && !isLocked() && canBindActors() )
    {
      onLockout();
    }

    m_lastTick = currTime;
  }

  void Encounter::reset()
  {
    unbindActors();
    removeBNpcs( true );
    removeEObjs();
    removePlayers();
    m_actorsInside.clear();
    m_pTimeline->reset( shared_from_this() );

    init();

    setEntranceEObjLocked( false );
    setExitEObjLocked( true );
  }

  void Encounter::removeBNpcs( bool removeBoss )
  {
    for( auto it = m_bnpcs.begin(); it != m_bnpcs.end(); )
    {
      bool remove = true;
      if( auto bossIt = m_bossBnpcs.find( it->second->getId() ); bossIt != m_bossBnpcs.end() )
      {
        remove = removeBoss;

        if( remove )
          m_bossBnpcs.erase( bossIt );
      }

      if( remove )
      {
        if( it->second->getBoundEncounterId() == m_id )
          unbindActor( it->second );

        m_pTeri->removeActor( it->second );
        it = m_bnpcs.erase( it );
      }
      else
      {
        ++it;
      }
    }
  }

  uint64_t Encounter::getStartTime() const
  {
    return m_startTime;
  }

  void Encounter::setStartTime( uint64_t startTime )
  {
    m_startTime = startTime;
  }

  EncounterStatus Encounter::getStatus() const
  {
    return m_status;
  }

  void Encounter::setStatus( EncounterStatus status )
  {
    const auto oldStatus = m_status;
    m_status = status;

    if( oldStatus != status )
      onChangeStatus( oldStatus, status );
  }

  void Encounter::addBNpc( Entity::BNpcPtr pBNpc, bool bind )
  {
    m_bnpcs[ pBNpc->getLayoutId() ] = pBNpc;

    if( bind )
      bindActor( pBNpc );
  }

  Entity::BNpcPtr Encounter::getBNpc( uint32_t layoutId ) const
  {
    auto bnpc = m_bnpcs.find( layoutId );
    if( bnpc != std::end( m_bnpcs ) )
      return bnpc->second;

    return nullptr;
  }

  void Encounter::removeBNpc( uint32_t layoutId )
  {
    Entity::BNpcPtr pBNpc;
    if( auto it = m_bnpcs.find( layoutId ); it != m_bnpcs.end() )
      pBNpc = it->second;

    m_bnpcs.erase( layoutId );

    if( pBNpc )
      unbindActor( pBNpc );
  }

  void Encounter::addPlayer( Entity::PlayerPtr pPlayer, bool bind )
  {
    m_playerList.emplace( pPlayer );

    if( bind )
      bindActor( pPlayer );
  }

  void Encounter::removePlayer( Entity::PlayerPtr pPlayer )
  {
    m_playerList.erase( pPlayer );
    m_playersInside.erase( pPlayer );
    unbindActor( pPlayer );
  }

  void Encounter::removePlayers()
  {
    std::set< Entity::PlayerPtr > toRemove = m_playersInside;
    for( auto& pPlayer : toRemove )
      removePlayer( pPlayer );

    m_playerList.clear();
    m_playersInside.clear();
  }

  const std::set< Entity::PlayerPtr >& Encounter::getPlayers() const
  {
    // todo: should this be playersInside?
    return m_playerList;
  }

  const std::set< Entity::PlayerPtr >& Encounter::getPlayersInside() const
  {
    return m_playersInside;
  }

  const std::set< Entity::GameObjectPtr >& Encounter::getActorsInside() const
  {
    return m_actorsInside;
  }

  TerritoryPtr Encounter::getTeriPtr()
  {
    return m_pTeri;
  }

  Event::DirectorPtr Encounter::getDirector()
  {
    return m_pDirector;
  }

  uint64_t Encounter::getLockoutTime() const
  {
    return m_lockoutTime;
  }

  bool Encounter::isLocked() const
  {
    return m_lockoutTime != 0;
  }

  void Encounter::onEnterRange( Entity::GameObjectPtr pActor )
  {
    // todo: FATE
    /*
     // FATEs
     if( m_type == EncounterType::Fate && !( pActor->getLevel() > m_requiredLevel + 9 ) )
       bindActor( pActor );
    //*/

    // todo: handle bnpcs from overworld that get converted to FATEs

    if( pActor->isPlayer() )
    {
      auto pPlayer = pActor->getAsPlayer();
      addPlayer( pPlayer, isLocked() );
      m_playersInside.emplace( pPlayer );

      // todo: (FATE) some FATEs change the bgm for the player on entering, handle this
      if( m_definition.bgmOnEnterRange != 0 )
      {

      }
    }
    else if( !pActor->isPlayer() && canBindActors() )
    {
      bindActor( pActor );
    }
    m_actorsInside.emplace( pActor );
  }

  void Encounter::onExitRange( Entity::GameObjectPtr pActor )
  {
    if( pActor->isPlayer() )
    {
      auto pPlayer = pActor->getAsPlayer();
      removePlayer( pPlayer );
      m_playersInside.erase( pPlayer );

      // todo: (FATE) restore teri idle/combat music
    }
    else if( pActor->isBattleNpc() )
    {
      auto pBNpc = pActor->getAsBNpc();
      // only unbind actors that weren't spawned by the encounter
      // todo: is this correct?
      unbindActor( pBNpc );
    }
    m_actorsInside.erase( pActor );
  }

  void Encounter::onChangeStatus( EncounterStatus oldStatus, EncounterStatus newStatus )
  {
    if( newStatus == EncounterStatus::FAIL )
    {
      // todo: reset(), init() will just clear the failTime anyway so should this be here?
      m_failTime = Common::Util::getTimeMs();
      // todo: FATEs should just despawn rather than reset

      // send no longer sealed message
      if( m_definition.placeName != 0 && isLocked() )
        if( auto pInstance = m_pTeri->getAsInstanceContent() )
          for( auto [ id, pPlayer ] : m_pTeri->getPlayers() )
            pInstance->sendEventLogMessage( *pPlayer, *pInstance, static_cast< uint32_t >( EncounterLogMessage::IsNoLongerSealed ), { m_definition.placeName } );

      // send bgm reset
      if( m_definition.bgmToRestore != 0 )
        if( auto pInstance = m_pTeri->getAsInstanceContent() )
          pInstance->setCurrentBGM( m_definition.bgmToRestore );

      reset();
    }
    else if( newStatus == EncounterStatus::SUCCESS )
    {
      unbindActors();

      // send no longer sealed message
      if( m_definition.placeName != 0 && isLocked() )
        if( auto pInstance = m_pTeri->getAsInstanceContent() )
          for( auto [ id, pPlayer ] : m_pTeri->getPlayers() )
            pInstance->sendEventLogMessage( *pPlayer, *pInstance, static_cast< uint32_t >( EncounterLogMessage::IsNoLongerSealed ), { m_definition.placeName } );


      auto bgmToRestore = m_definition.bgmOnFinishTeri != 0 ? m_definition.bgmOnFinishTeri : m_definition.bgmToRestore;
      // send bgm
      if( bgmToRestore != 0 )
      {
        if( auto pInstance = m_pTeri->getAsInstanceContent() )
          pInstance->setCurrentBGM( bgmToRestore );
      }

      m_finishTime = Common::Util::getTimeMs();
      m_lockoutTime = 0;

      // todo: despawn entrance eobjs?
      setEntranceEObjLocked( false );
      setExitEObjLocked( false );

      // todo: this causes entrance eobj to not despawn
      removeEObjs();
    }
    else if( newStatus == EncounterStatus::IDLE )
    {
      // send no longer sealed message
      if( m_definition.placeName != 0 && isLocked() )
        if( auto pInstance = m_pTeri->getAsInstanceContent() )
          for( auto [ id, pPlayer ] : m_pTeri->getPlayers() )
            pInstance->sendEventLogMessage( *pPlayer, *pInstance, static_cast< uint32_t >( EncounterLogMessage::IsNoLongerSealed ), { m_definition.placeName } );

      // send bgm reset
      if( m_definition.bgmToRestore != 0 )
        if( auto pInstance = m_pTeri->getAsInstanceContent() )
          pInstance->setCurrentBGM( m_definition.bgmToRestore );

      reset();
    }
    else if( newStatus == EncounterStatus::ACTIVE )
    {
      m_startTime = Common::Util::getTimeMs();

      if( m_definition.placeName != 0 )
        if( auto pInstance = m_pTeri->getAsInstanceContent() )
          for( auto [ id, pPlayer ] : m_pTeri->getPlayers() )
            pInstance->sendEventLogMessage( *pPlayer, *pInstance, static_cast< uint32_t >( EncounterLogMessage::WillBeSealed ), { m_definition.placeName } );

      if( m_definition.bgmInCombat != 0 )
        if( auto pInstance = m_pTeri->getAsInstanceContent() )
          pInstance->setCurrentBGM( m_definition.bgmInCombat );
    }
  }

  void Encounter::onLockout()
  {
    m_playerList = m_playersInside;

    for( auto& pActor : m_actorsInside )
      bindActor( pActor );

    if( m_definition.placeName != 0 )
      if( auto pInstance = m_pTeri->getAsInstanceContent() )
       for( auto [ id, pPlayer ] : m_pTeri->getPlayers() )
          pInstance->sendEventLogMessage( *pPlayer, *pInstance, static_cast< uint32_t >( EncounterLogMessage::IsSealed ), { m_definition.placeName } );

    setEntranceEObjLocked( true );
    setExitEObjLocked( true );
    m_lockoutTime = Common::Util::getTimeMs();
  }

  void Encounter::setEntranceEObjLocked( bool locked )
  {
    for( auto& eobj : m_entranceEObjs )
    {
      Entity::EventObjectPtr pEObj = eobj.second;

      if( pEObj )
      {
        if( locked )
        {
          pEObj->setPermissionInvisibility( 0 );
          pEObj->setCollisionEnabled( true );
        }
        else
        {
          pEObj->setPermissionInvisibility( 1 );
          pEObj->setCollisionEnabled( false );
        }
      }
    }
  }

  void Encounter::setExitEObjLocked( bool locked )
  {
    for( auto& eobj : m_exitEObjs )
    {
      Entity::EventObjectPtr pEObj = eobj.second;

      if( pEObj )
      {
        if( locked )
        {
          pEObj->setPermissionInvisibility( 0 );
          pEObj->setCollisionEnabled( true );
        }
        else
        {
          pEObj->setPermissionInvisibility( 1 );
          pEObj->setCollisionEnabled( false );
        }
      }
    }
  }

  static float cross2D( const Encounter::Point2D& a, const Encounter::Point2D& b, const Encounter::Point2D& c )
  {
    return ( b.x - a.x ) * ( c.z - a.z ) - ( b.z - a.z ) * ( c.x - a.x );
  }

  bool Encounter::isPositionInside( const Common::Vector3& pos ) const
  {
    switch( m_definition.shape )
    {
      case EncounterShape::CYLINDER:
      {
        auto radius = m_definition.position2.x;
        auto height = m_definition.position2.y;

        auto distance = Common::Util::distance2D( m_position.x, m_position.z, pos.x, pos.z );
        auto dY = std::fabs( m_position.y - pos.y );

        return distance <= radius && dY <= height;
      }
      break;
      case EncounterShape::BOX:
      {
        auto min = m_definition.position;
        auto max = m_definition.position2;

        return ( pos.x >= min.x && pos.x <= max.x ) &&
               ( pos.y >= min.y && pos.y <= max.y ) &&
               ( pos.z >= min.z && pos.z <= max.z );
      }
      break;
      case EncounterShape::POLYGON:
      {
        Point2D point = { pos.x, pos.z };
        const auto& polygon = m_hull.points;
        if( polygon.size() < 3 )
          return false;

        bool hasPos = false;
        bool hasNeg = false;

        for( size_t i = 0; i < polygon.size(); ++i )
        {
          const Point2D& a = polygon[ i ];
          const Point2D& b = polygon[ ( i + 1 ) % polygon.size() ];
          const float c = cross2D( a, b, point );
          hasPos = hasPos || c > 0.0001f;
          hasNeg = hasNeg || c < -0.0001f;
          if( hasPos && hasNeg )
            return false;
        }
        return pos.y >= m_hull.minY && pos.y <= m_hull.maxY;
      }
      break;
      default:
        break;
    }
    return false;
  }

  Entity::EventObjectPtr Encounter::getEObjByBaseId( uint32_t baseId ) const
  {
    for( const auto& eobj : m_eobjs )
      if( eobj.second->getBaseId() == baseId )
        return eobj.second;

    return nullptr;
  }

  Entity::EventObjectPtr Encounter::getEObjByName( const std::string& name ) const
  {
    auto it = m_eobjs.find( name );
    if( it != m_eobjs.end() )
      return it->second;

    return nullptr;
  }

  void Encounter::removeEObj( Entity::EventObjectPtr pEObj )
  {
    m_entranceEObjs.erase( pEObj->getName() );
    m_exitEObjs.erase( pEObj->getName() );
    m_eobjs.erase( pEObj->getName() );

    unbindActor( pEObj );

    // todo: remove eobjs/reset their state?
    /*
    if( auto it = m_setupEObjs.find( pEObj->getName() ); it != m_setupEObjs.end() )
    {
      auto status = getStatus();
      auto flag = static_cast< uint8_t >( it->second.entityRemoveFlag );
      constexpr auto SuccessFlag = static_cast< uint8_t >( EncounterEntityRemoveFlag::OnSuccess );
      constexpr auto FailFlag = static_cast< uint8_t >( EncounterEntityRemoveFlag::OnFail );

      if( ( status == EncounterStatus::SUCCESS && flag & SuccessFlag ) || ( status == EncounterStatus::FAIL && flag & FailFlag ) )
      {
        pEObj->setPermissionInvisibility( it->second.permissionInvisibility );
        // todo: this doesnt despawn eobjs client side?
        // m_pTeri->removeActor( pEObj );
      }
    }
    //*/
  }

  void Encounter::removeEObjs()
  {
    std::map< std::string, Entity::EventObjectPtr > toRemove = m_eobjs;
    
    for( auto& eobj : toRemove )
    {
      auto pEObj = eobj.second;

      unbindActor( pEObj );
      removeEObj( pEObj );
    }

    m_entranceEObjs.clear();
    m_exitEObjs.clear();
    m_eobjs.clear();
  }

  bool Encounter::canBindActors() const
  {
    auto elapsed = Common::Util::getTimeMs() - m_startTime;

    return ( m_status == EncounterStatus::ACTIVE && m_startTime > 0 && m_definition.hasLockout && elapsed >= 15000 );
  }

  void Encounter::bindActor( Entity::GameObjectPtr pActor )
  {
    pActor->setBoundEncounterId( m_id );
    m_boundActors.emplace( pActor );

    /*
     auto pChara = pActor->getAsChara();
     auto pPlayer = pActor->getAsPlayer();

     if( pChara && pChara->getPet() )
       bindActor( pChara->getPet() );

     if( pPlayer && pPlayer->getCompanion() )
       bindActor( pChara->getCompanion() );
    //*/
  }

  void Encounter::unbindActor( Entity::GameObjectPtr pActor )
  {
    if( pActor->getBoundEncounterId() == m_id )
      pActor->setBoundEncounterId( 0 );

    m_boundActors.erase( pActor );

    /*
     auto pChara = pActor->getAsChara();
     auto pPlayer = pActor->getAsPlayer();

     if( pChara && pChara->getPet() )
       unbindActor( pChara->getPet() );

     if( pPlayer && pPlayer->getCompanion() )
       unbindActor( pChara->getCompanion() );
    //*/
  }

  void Encounter::unbindActors()
  {
    for( auto& pActor : m_boundActors )
      pActor->setBoundEncounterId( 0 );

    m_boundActors.clear();
  }

  bool Encounter::isActorBound( Entity::GameObjectPtr pActor ) const
  {
    return m_boundActors.find( pActor ) != m_boundActors.end();
  }

  bool Encounter::callMechanic( const std::string& name, const std::string& func, nlohmann::json& args )
  {
    return m_pTimeline && m_pTimeline->callMechanic( name, func, args );
  }

  void Encounter::setPos( const Common::Vector3& pos )
  {
    m_position = pos;
  }

  Common::Vector3 Encounter::getPos() const
  {
    return m_position;
  }

  void Encounter::setTimelinePack( const std::string& path )
  {
    m_pTimeline = TimelinePack::createTimelinePack( path );

    if( m_pTimeline )
    {
      m_pTimeline->setEncounter( shared_from_this() );
      Logger::info( "Encounter::setTimelinePack {} set TimelinePack to {}", m_definition.key, path );
    }
    else
    {
      Logger::info( "Encounter::setTimelinePack {} unable to find Timeline by path: {}", m_definition.key, path );
    }
  }

  void Encounter::setTimelinePack( TimelinePackPtr pTimelinePack )
  {
    m_pTimeline = pTimelinePack;

    if( m_pTimeline )
    {
      m_pTimeline->setEncounter( shared_from_this() );
      Logger::info( "Encounter::setTimelinePack {} set TimelinePack to {}", m_definition.key, m_pTimeline->getPath() );
    }
    else
    {
      Logger::info( "Encounter::setTimelinePack {} unset TimelinePack", m_definition.key );
    }
  }

  TimelinePackPtr Encounter::getTimelinePack()
  {
    return m_pTimeline;
  }

  void Encounter::handleInRangeActors( const std::set< Entity::GameObjectPtr >& inRange )
  {
    for( auto& pActor : inRange )
    {
      if( pActor->getBoundEncounterId() != m_id && isPositionInside( pActor->getPos() ) )
      {
        onEnterRange( pActor );
      }
    }

    auto tmpActorsInside = m_actorsInside;
    for( auto& pActor : tmpActorsInside )
    {
      if( pActor->getTerritoryId() != m_pTeri->getGuId() || pActor->getBoundEncounterId() == m_id && !isPositionInside( pActor->getPos() ) )
      {
        onExitRange( pActor );
      }
    }

    m_lastRangeTick = Common::Util::getTimeMs();
  }

  bool Encounter::loadEncounterShape( const std::string& path )
  {
    auto fmtPath = fmt::format( std::string( "data/encounterShapes/{}.json" ), path );
    nlohmann::json json;
    std::ifstream f( fmtPath );

    if( f.good() )
    {
      f >> json;
      f.close();
    }
    else
    {
      Logger::error( "Encounter::loadEncounterShape: Unable to load encounter shape at {}", path );
      return false;
    }

    const auto& clippedHull2DJson = json.at( "clippedHull2D" );
    for( const auto& v : clippedHull2DJson )
    {
      auto point = v.get< std::vector< float > >();
      m_hull.points.push_back( { point[ 0 ], point[ 1 ] } );
    }

    auto anchor = json.at( "anchor" ).get< std::vector< float > >();
    m_hull.anchor.x = anchor[ 0 ];
    m_hull.anchor.y = anchor[ 1 ];
    m_hull.anchor.z = anchor[ 2 ];

    const auto& yRangeJson = json.at( "yRange" );
    auto yRange = yRangeJson.get< std::vector< float > >();
    m_hull.minY = yRange[ 0 ];
    m_hull.maxY = yRange[ 1 ];

    return true;
  }
}
