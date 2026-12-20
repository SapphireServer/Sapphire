#ifndef SAPPHIRE_INSTANCEOBJECTCACHE_H
#define SAPPHIRE_INSTANCEOBJECTCACHE_H

#include <memory>
#include <unordered_map>
#include <map>
#include <set>
#include <Common.h>

struct MapRangeEntry;
struct ExitRangeEntry;
struct PopRangeEntry;
struct EventObjectEntry;
struct EventNPCEntry;
struct EventRangeEntry;
struct SharedGroupEntry;


namespace Sapphire
{
  class Framework;

  template< typename T >
  class ObjectCache
  {

    using ObjectPtr = std::shared_ptr< T >;
    using ObjectMap = std::unordered_map< uint32_t, ObjectPtr >;
    using ZoneObjectCache = std::unordered_map< uint16_t, ObjectMap >;

    ZoneObjectCache m_objectCache;

  public:
    ObjectPtr get( uint16_t zoneId, uint32_t id )
    {
      auto zoneIt = m_objectCache.find( zoneId );
      if( zoneIt != m_objectCache.end() )
      {
        auto rangeIt = zoneIt->second.find( id );
        if( rangeIt != zoneIt->second.end() )
        {
          return rangeIt->second;
        }
      }

      for( auto& entry : m_objectCache )
      {
        auto rangeIt = entry.second.find( id );
        if( rangeIt != entry.second.end() )
        {
          return rangeIt->second;
        }
      }
      return nullptr;
    }

    ObjectMap* getAll( uint16_t zoneId )
    {
      auto it = m_objectCache.find( zoneId );
      if( it != m_objectCache.end() )
      {
        return &it->second;
      }
      return nullptr;
    }

    void insert( uint16_t zoneId, std::shared_ptr< T > entry )
    {
      m_objectCache[ zoneId ][ entry->header.InstanceID ] = std::move( entry );
    }

    size_t size() const
    {
      size_t size = 0;
      for( auto it = m_objectCache.begin(); it != m_objectCache.end(); ++it )
        size += it->second.size();

      return size;
    }
  };

  class InstanceObjectCache
  {
  public:
    using MapRangePtr = std::shared_ptr< MapRangeEntry >;
    using ExitRangePtr = std::shared_ptr< ExitRangeEntry >;
    using PopRangePtr = std::shared_ptr< PopRangeEntry >;
    using EObjPtr = std::shared_ptr< EventObjectEntry >;
    using ENpcPtr = std::shared_ptr< EventNPCEntry >;
    using EventRangePtr = std::shared_ptr< EventRangeEntry >;
    using SharedGroupPtr = std::shared_ptr< SharedGroupEntry >;

    using EObjMapPtr = std::unordered_map< uint32_t, EObjPtr >*;
    using ENpcMapPtr = std::unordered_map< uint32_t, ENpcPtr >*;

    using SharedGroupMapPtr = std::unordered_map< uint32_t, SharedGroupPtr >*;

    struct PopRangeInfo
    {
      Common::Vector3 m_pos;
      float m_rotation;
      uint16_t m_territoryTypeId;
    };

    enum GimmickRectTrigger : uint32_t
    {
      Unknown = 0,
      Custcene = 1,
      TwoStepYesNo = 3,
      // param0 PopRange, param1 LogMesage
      DutyWarp = 6,
      Unknown7 = 7,
      // param0 GimmickJump, param1 PopRange/other
      Jump = 8,
      // GimmickRect row 1478 only, sits at x/z of wormhole effect
      OzmaWormhole = 9,
      // GimmickRect row 1499 only, sits below ozma main arena
      OzmaFall = 10
    };

    struct GimmickRect
    {
      struct
      {
        uint32_t InstanceID;
      } header;

      EventRangePtr m_pEventRange;
      uint32_t m_param0[ 4 ];
      uint32_t m_param1[ 4 ];
      GimmickRectTrigger m_triggerIn;
      GimmickRectTrigger m_triggerOut;
    };

    using GimmickRectPtr = std::shared_ptr< GimmickRect >;

    InstanceObjectCache();
    ~InstanceObjectCache() = default;

    MapRangePtr getMapRange( uint16_t zoneId, uint32_t mapRangeId );
    ExitRangePtr getExitRange( uint16_t zoneId, uint32_t exitRangeId );
    PopRangePtr getPopRange( uint32_t popRangeId );

    std::shared_ptr< PopRangeInfo > getPopRangeInfo( uint32_t popRangeId );


    EObjPtr getEObj( uint32_t eObjId );
    EObjPtr getEObjByBaseId( uint16_t zoneId, uint32_t baseId );
    ENpcPtr getENpc( uint32_t eNpcId );

    EObjMapPtr getAllEObj( uint16_t zoneId );
    ENpcMapPtr getAllENpc( uint16_t zoneId );
    SharedGroupMapPtr getAllSharedGroups( uint16_t zoneId );

    EventRangePtr getEventRange( uint32_t eventRangeId );

    SharedGroupPtr getSharedGroup( uint16_t zoneId, uint32_t instanceId );

    std::set< MapRangePtr > getMapRangesAtPos( uint16_t zoneId, const Common::Vector3& pos );

    std::set< EventRangePtr > getEventRangesAtPos( uint16_t zoneId, const Common::Vector3& pos );

    std::set< GimmickRectPtr > getGimmickRectsAtPos( uint16_t zoneId, const Common::Vector3& pos );

    GimmickRectPtr getGimmickRect( uint16_t zoneId, uint32_t instanceId );

  private:
    ObjectCache< MapRangeEntry > m_mapRangeCache;
    ObjectCache< ExitRangeEntry > m_exitRangeCache;
    ObjectCache< PopRangeEntry > m_popRangeCache;
    ObjectCache< EventObjectEntry > m_eobjCache;
    ObjectCache< EventNPCEntry > m_enpcCache;
    ObjectCache< EventRangeEntry > m_eventRangeCache;
    ObjectCache< SharedGroupEntry > m_sharedGroupCache;

    ObjectCache< GimmickRect > m_gimmickRectCache;

    std::map< std::pair< uint16_t, uint32_t >, uint32_t > m_eobjBaseInstanceMap;
    std::shared_ptr< Framework > m_pFramework;

  };

}


#endif //SAPPHIRE_INSTANCEOBJECTCACHE_H
