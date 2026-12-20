#include <stdio.h>
#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <cstdint>
#include <string>
#include <iostream>
#include <chrono>
#include <fstream>
#include <regex>
#include <map>
#include <vector>
#include <set>
#include <variant>
#include <cmath>
#include <Util/Util.h>
#include <Util/UtilMath.h>
#include <Util/CrashHandler.h>

#include <datReader/DatCategories/bg/pcb.h>
#include <datReader/DatCategories/bg/lgb.h>
#include <datReader/DatCategories/bg/sgb.h>

#include <Exd/ExdData.h>
#include <Logging/Logger.h>

#include <GameData.h>
#include <File.h>
#include <DatCat.h>
#include <ExdData.h>
#include <ExdCat.h>
#include <Exd.h>

#include <filesystem>

#include "vec3.h"
#include "matrix4.h"

[[maybe_unused]] Sapphire::Common::Util::CrashHandler crashHandler;
Sapphire::Data::ExdData g_exdData;

using namespace Sapphire;
using namespace std::chrono_literals;
namespace fs = std::filesystem;


std::string buildStateComment( const SGB_FILE& sgbFile, const char* data, std::size_t size )
{
  constexpr std::size_t settingsSize = 36;
  constexpr std::size_t timelineIdsOffset = 5;
  constexpr std::size_t timelineSlotCount = 16;
  static_assert( sizeof( SGB_HEADER ) == 20, "Unexpected SGB scene base" );

  if( sgbFile.scene.SGSettings == 0 )
  {
    return {};
  }

  const auto settingsOffset = sizeof( SGB_HEADER ) + sgbFile.scene.SGSettings;
  if( !data || settingsOffset < 0 || settingsOffset > size ||
      size - std::size_t( settingsOffset ) < settingsSize )
  {
    return {};
  }

  const auto* timelineIds = reinterpret_cast< const uint8_t* >( data ) + settingsOffset + timelineIdsOffset;
  std::string states;
  for( auto slot = 0; slot < timelineSlotCount; ++slot )
  {
    const auto memberId = timelineIds[ slot ];
    if( memberId == 0 )
      continue;

    const auto timeline = std::find_if( sgbFile.timelines.begin(), sgbFile.timelines.end(),
                                        [ memberId ]( const SGTimeline_t& candidate )
                                        {
                                           return candidate.MemberID == memberId;
                                        });

    if( timeline == sgbFile.timelines.end() )
      continue;

    const auto timelineIndex = timeline - sgbFile.timelines.begin();
    if( timelineIndex >= sgbFile.timelineNames.size() )
      continue;

    if( states.empty() )
    {
      states = "    // States -> ";
    }
    states +=
            sgbFile.timelineNames[ timelineIndex ] + " (mask: " + std::to_string( 1u  << slot ) + ") ";
  }
  if( !states.empty() )
  {
    states += '\n';
  }
  return states;
}



// garbage to ignore models
bool ignoreModels = false;
//std::string gamePath( "/mnt/c/Program Files (x86)/Steam/steamapps/common/FINAL FANTASY XIV Online/game/sqpack" );
//std::string gamePath( "C:\\SquareEnix\\FINAL FANTASY XIV - A Realm Reborn\\game\\sqpack" );
std::string gamePath( "H:\\Games\\ffxiv3.35\\game\\sqpack" );
std::unordered_map< uint32_t, std::string > eobjNameMap;
std::unordered_map< uint32_t, std::string > eobjSgbPathMap;
std::unordered_map< uint32_t, std::string > placeNames;

// taken from saintcoinach
struct MapInfo
{
  uint32_t sizeFactor{ 100 };

  float toMapCoordinate2D( int value, int offset )
  {
    auto c = sizeFactor / 100.0;
    auto offsetValue = value + offset;
    return ( 41.0 / c ) * ( offsetValue / 2048.0 ) + 1.f;
  }

  float toMapCoordinate3D( float value, int offset )
  {
    auto c = sizeFactor / 100.f;
    auto offsetValue = ( value + offset ) * c;

    return ( ( 41.f / c ) * ( ( offsetValue + 1024.f ) / 2048.f ) ) + 1.f;
  }
};

struct instanceContent
{
  uint32_t id;
  std::string name;
  std::string zoneName;
  uint32_t teriId;
  uint8_t type;
  uint32_t mapId;
};

std::vector< instanceContent > contentList;
xiv::dat::GameData* g_gameData = nullptr;

void initExd( const std::string& gamePath )
{
  g_gameData = g_gameData ? g_gameData : new xiv::dat::GameData( gamePath );
}

std::unordered_map< std::string, std::string > g_nameMap;
std::string zoneNameToPath( const std::string& name )
{
  std::string path;

  auto it = g_nameMap.find( Common::Util::toLowerCopy( name ) );
  if( it != g_nameMap.end() )
    return it->second;

  auto teriIdList = g_exdData.getIdList< Excel::TerritoryType >();
  for( auto teriId : teriIdList )
  {
    auto teri = g_exdData.getRow< Excel::TerritoryType >( teriId );
    if( !teri )
      continue;
    
    auto teriName = teri->getString( teri->data().Name );
    auto teriPath = teri->getString( teri->data().LVB );
    
    if( teriName.empty() )
      continue;
    
    if( Common::Util::toLowerCopy( name ) == Common::Util::toLowerCopy( teriName ) )
    {
      path = teriPath;
      break;
    }
  }

  if( !path.empty() )
  {
    path = std::string( "bg/" ) + path.substr( 0, path.find( "/level/" ) );
    Logger::debug( "Found path for {0}: {1}", name, path );
    g_nameMap[ Common::Util::toLowerCopy( name ) ] = path;
  }
  else
  {
    throw std::runtime_error( "Unable to find path for " + name );
  }

  return path;
}

void loadEobjNames()
{
  auto nameIdList = g_exdData.getIdList< Excel::EObj >();
  for( auto id : nameIdList )
  {
    auto eObjName = g_exdData.getRow< Excel::EObj >( id );
    if( !eObjName )
      continue;

    if( !eObjName->getString( eObjName->data().Text.SGL ).empty() )
      eobjNameMap[ id ] = eObjName->getString( eObjName->data().Text.SGL );

    auto exportedSGRow = g_exdData.getRow< Excel::ExportedSG >( eObjName->data().SharedGroup );
    if( !exportedSGRow )
      continue;

    if( !exportedSGRow->getString( exportedSGRow->data().SGFilePath ).empty() )
      eobjSgbPathMap[ id ] = exportedSGRow->getString( exportedSGRow->data().SGFilePath );
  }
}

void loadAllInstanceContentEntries()
{
  auto ttRows = g_exdData.getRows< Excel::TerritoryType >();
  auto cfcIdList = g_exdData.getIdList< Excel::InstanceContent >();
  
  for( auto cfcId : cfcIdList )
  {

    auto cfc = g_exdData.getRow< Excel::InstanceContent >( cfcId );
    if( !cfc )
      continue;
    
    uint16_t teriId = cfc->data().TerritoryType;
    auto tt = g_exdData.getRow< Excel::TerritoryType >( teriId );
    if( !tt )
      continue;
    uint16_t contentId = cfcId;
    uint8_t type;
    std::string name;

    type = cfc->data().Type;
    name = cfc->getString( cfc->data().Text.Name );

  /*  else if( cfc->contentLinkType == 5 )
    { 
      auto qb = g_exdData.get< Sapphire::Data::QuestBattle >( cfc->content );
      if( !qb )
        continue;
      auto q = g_exdData.get< Sapphire::Data::Quest >( qb->quest );
      if( !q )
        continue;
      type = 7;
      name = q->name;
    }
    else
      continue;*/
    
    if( name.empty() )
      continue;
    
    auto i = 0;
    while( ( i = name.find( ' ' ) ) != std::string::npos )
      name = name.replace( name.begin() + i, name.begin() + i + 1, { '_' } );
    
    std::string remove = ",_ '()[]-\x1a\x1\x2\x1f\x1\x3.:";
    Common::Util::eraseAllIn( name, remove );
    if( !name.empty() && static_cast< unsigned char >( name[ 0 ] ) < 0x80 )
      name[ 0 ] = static_cast< char >( std::toupper( static_cast< unsigned char >( name[ 0 ] ) ) );

    instanceContent content;
    content.id = contentId;
    content.teriId = teriId;
    content.name = name;
    content.zoneName = tt->getString( tt->data().Name );
    content.mapId = tt->data().Map;
    content.type = type;

    contentList.push_back( content );
  }

  auto qbIdList = g_exdData.getIdList< Excel::QuestBattle >();
  for( auto qbId : qbIdList )
  {
    uint8_t type = 7;
    std::string name;
    auto qb = g_exdData.getRow< Excel::QuestBattle >( qbId );
    if( !qb )
      continue;

    auto quest = g_exdData.getRow< Excel::Quest >( qb->data().Quest );

    if( !quest )
      continue;

    name = quest->getString( quest->data().Text.Name );
    if( name.empty() )
      continue;
    auto i = 0;
    while( ( i = name.find( ' ' ) ) != std::string::npos )
      name = name.replace( name.begin() + i, name.begin() + i + 1, { '_' } );

    std::string remove = ",_ '()[]-\x1a\x1\x2\x1f\x1\x3.:\"";
    Common::Util::eraseAllIn( name, remove );
    if( !name.empty() && static_cast< unsigned char >( name[ 0 ] ) < 0x80 )
      name[ 0 ] = static_cast< char >( std::toupper( static_cast< unsigned char >( name[ 0 ] ) ) );

    instanceContent content;
    content.id = qbId;
    content.name = name;
    content.zoneName = fmt::format( "e0{:03d}", qbId + 1 );

    for( const auto& row : ttRows )
    {
      if( row.second->getString( row.second->data().Name ) == content.name )
      {
        content.teriId = row.first;
        content.mapId = row.second->data().Map;
        break;
      }
    }
    content.type = type;

    
    contentList.push_back( content );

  }
}

std::string escapeCppString( const std::string& value )
{
  constexpr char hex[] = "0123456789ABCDEF";
  std::string escaped;
  escaped.reserve( value.size() );
  bool previousWasHexEscape = false;

  for( const unsigned char c : value )
  {
    switch( c )
    {
      case '\\':
        escaped += "\\\\";
        previousWasHexEscape = false;
        break;
      case '"':
        escaped += "\\\"";
        previousWasHexEscape = false;
        break;
      case '\n':
        escaped += "\\n";
        previousWasHexEscape = false;
        break;
      case '\r':
        escaped += "\\r";
        previousWasHexEscape = false;
        break;
      case '\t':
        escaped += "\\t";
        previousWasHexEscape = false;
        break;
      default:
        if( c >= 0x20 && c <= 0x7e )
        {
          const bool isHexDigit = ( c >= '0' && c <= '9' ) ||
                                  ( c >= 'A' && c <= 'F' ) ||
                                  ( c >= 'a' && c <= 'f' );
          if( previousWasHexEscape && isHexDigit )
            escaped += "\"\"";

          escaped += static_cast< char >( c );
          previousWasHexEscape = false;
        }
        else
        {
          // A following escape starts with a backslash and therefore ends this
          // escape. A separator is needed only before a literal hex digit.
          escaped += "\\x";
          escaped += hex[ c >> 4 ];
          escaped += hex[ c & 0x0f ];
          previousWasHexEscape = true;
        }
        break;
    }
  }

  return escaped;
}

std::string_view getPlacename( uint32_t id )
{
  if( placeNames.empty() )
  {
    const auto rows = g_exdData.getRows< Excel::PlaceName >();
    for( const auto& row : rows )
      placeNames[ row.first ] = row.second->getString( row.second->data().Text.SGL );
  }

  if( auto it = placeNames.find( id ); it != placeNames.end() )
    return it->second;

  return "";
}

// todo: i don't trust the overloads enough
template< typename TVec >
vec3 toVec3( const TVec& value )
{
  return { value.x, value.y, value.z };
}

vec3 applyRotation( vec3 value, const vec3& rotation )
{
  value = value * matrix4::rotateX( rotation.x );
  value = value * matrix4::rotateY( rotation.y );
  value = value * matrix4::rotateZ( rotation.z );
  return value;
}

vec3 applyTransform( vec3 value, const vec3& scale, const vec3& rotation, const vec3& translation )
{
  value.x *= scale.x;
  value.y *= scale.y;
  value.z *= scale.z;

  value = applyRotation( value, rotation );

  value.x += translation.x;
  value.y += translation.y;
  value.z += translation.z;

  return value;
}

vec3 scaleExtents( const vec3& extents, const vec3& scale )
{
  return { std::fabs( extents.x * scale.x ), std::fabs( extents.y * scale.y ), std::fabs( extents.z * scale.z ) };
}

float wrapAngle( float angle )
{
  return std::atan2( std::sin( angle ), std::cos( angle ) );
}

float toGameYaw( float yaw )
{
  return wrapAngle( -yaw );
}

float directionFromForward( const vec3& forward )
{
  return wrapAngle( std::atan2( -forward.x, forward.z ) );
}

float composeCollisionRotation( const vec3& parentRotation, const vec3& localRotation )
{
  auto forward = applyRotation( vec3{ 0.0f, 0.0f, 1.0f }, localRotation );
  forward = applyRotation( forward, parentRotation );
  return directionFromForward( forward );
}

int main( int argc, char* argv[] )
{
  auto startTime = std::chrono::system_clock::now();
  auto entryStartTime = std::chrono::system_clock::now();

  Logger::init( "Event Object Parser" );

  std::vector< std::string > argVec( argv + 1, argv + argc );
  // todo: support expansions
  std::string zoneName = "r2t2";
  ignoreModels = true;
  if( argc > 1 )
  {
    std::string tmpPath( argv[ 1 ] );
    if( !tmpPath.empty() )
      gamePath = argv[ 1 ];
  }

  if( argc > 2 )
  {
    zoneName = argv[ 2 ];
  }

  Logger::info( "Setting up EXD data" );
  if( !g_exdData.init( gamePath ) )
  {
    Logger::fatal( "Error setting up EXD data " );
    return 0;
  }

  std::map< uint8_t, std::string > instanceContentTypeMap;
  instanceContentTypeMap[ 0 ] = "";
  instanceContentTypeMap[ 1 ] = "raids";
  instanceContentTypeMap[ 2 ] = "dungeons";
  instanceContentTypeMap[ 3 ] = "guildhests";
  instanceContentTypeMap[ 4 ] = "trials";
  instanceContentTypeMap[ 5 ] = "pvp/thefeast";
  instanceContentTypeMap[ 6 ] = "pvp";
  instanceContentTypeMap[ 7 ] = "questbattles";
  instanceContentTypeMap[ 8 ] = "hallofthenovice";
  instanceContentTypeMap[ 9 ] = "deepdungeon";
  instanceContentTypeMap[ 10 ] = "treasurehunt";
  instanceContentTypeMap[ 11 ] = "events";
  instanceContentTypeMap[ 12 ] = "pvp/rivalwings";
  instanceContentTypeMap[ 13 ] = "maskedcarnivale"; // todo: better name?
  instanceContentTypeMap[ 14 ] = "goldsaucer/mahjong";
  instanceContentTypeMap[ 15 ] = "goldsaucer";

  if( !fs::exists( "instance.tmpl" ) )
    throw std::runtime_error( "instance.tmpl is missing in working directory" );

  try
  {
    initExd( gamePath );
  }
  catch( std::runtime_error error )
  {
    Logger::error( error.what() );
  }
  
  loadAllInstanceContentEntries();
  loadEobjNames();

  for( auto entry : contentList )
  {
    std::string eobjects = "    Entity::EventObjectPtr pEObj;\n\n";
    std::string popranges = "";

    entryStartTime = std::chrono::system_clock::now();
    zoneName = entry.zoneName;
    try
    {
      std::unordered_map< uint32_t, SharedGroupEntry* > m_sharedGroupMap;
      std::map< uint32_t, EventObjectEntry* > m_eventObjectMap;
      std::map< uint32_t, std::string > m_eventObjectStrings;

      const auto& zonePath = zoneNameToPath( zoneName );
      std::string bgLgbPath( zonePath + "/level/bg.lgb" );
      std::string planmapLgbPath( zonePath + "/level/planmap.lgb" );
      std::string planeventLgbPath( zonePath + "/level/planevent.lgb" );
      std::string plannerFilePath( zonePath + "/level/planner.lgb" );

      auto bgFile = g_gameData->getFile( bgLgbPath );
      auto planmapFile = g_gameData->getFile( planmapLgbPath );
      auto planeventFile = g_gameData->getFile( planeventLgbPath );
      //auto plannerFile = g_gameData->getFile( plannerFilePath );
      
      auto bgData = bgFile->access_data_sections().at( 0 );
      auto planmapData = planmapFile->access_data_sections().at( 0 );
      auto planeventData = planeventFile->access_data_sections().at( 0 );
      //auto plannerData = plannerFile->access_data_sections().at( 0 );

      LGB_FILE bgLgb( &bgData[ 0 ], "bg" );
      LGB_FILE planmapLgb( &planmapData[ 0 ], "planmap" );
      LGB_FILE planeventLgb( &planeventData[ 0 ], "planevent" );
      //LGB_FILE planerLgb( &plannerData[ 0 ], "planner" );

      std::unique_ptr< xiv::dat::File > vfxFile;
      std::vector< LGB_FILE > lgbList{ bgLgb, planmapLgb, planeventLgb };
      const auto vfxPath = zonePath + "/level/vfx.lgb";
      try
      {
        if( g_gameData->doesFileExist( vfxPath ) )
        {
          vfxFile = g_gameData->getFile( vfxPath );
          const LGB_FILE::AssetTypeFilter sharedGroups = []( eAssetType type ) { return type == eAssetType::SharedGroup; };
          lgbList.emplace_back( vfxFile->access_data_sections().at( 0 ).data(), "vfx", &sharedGroups );
        }
      }
      catch( const std::exception& e )
      {
        Logger::warn( "Unable to load {}: {}", vfxPath, e.what() );
      }

      uint32_t totalGroups = 0;
      uint32_t totalGroupEntries = 0;
      uint32_t count = 0;

      uint8_t permissionInv = 0;

      std::set< std::shared_ptr< MapRangeEntry > > mapRangeCache;
      for( const auto& lgb : lgbList )
      {
        for( const auto& group : lgb.groups )
        {
          totalGroups++;
          for( const auto& pEntry : group.entries )
          {
            if( pEntry->getType() == SharedGroup )
            {
              auto pGimmick = dynamic_cast< SharedGroupEntry* >( pEntry.get() );
              m_sharedGroupMap.emplace( pEntry->header.InstanceID, pGimmick );
            }
            else if( pEntry->getType() == MapRange )
            {
              auto pMapRange = std::dynamic_pointer_cast< MapRangeEntry >( pEntry );
              mapRangeCache.emplace( pMapRange );
            }
          }
        }
      }

      std::map< std::string, uint32_t > nameMap;
      for( const auto& lgb : lgbList )
      {
        for( const auto& group : lgb.groups )
        {
          for( const auto& pEntry : group.entries )
          {
            if( pEntry->getType() == eAssetType::PopRange )
            {
              auto closestMapId = entry.mapId;

              const auto& transform = pEntry->header.Transformation;
              const auto& pos = transform.Translation;
              const auto& rot = transform.Rotation.y;
              std::string popRangeComment = "  //";

              float prevDist = 100.f;
              for( const auto& pMapRange : mapRangeCache  )
              {
                const auto& pos2 = pMapRange->header.Transformation.Translation;

                float dX = pos.x - pos2.x;
                float dY = pos.y - pos2.y;
                float dZ = pos.z - pos2.z;

                auto dist = Common::Util::distance( pos.x, pos.y, pos.z, pos2.x, pos2.y, pos2.z );
                if( dist < prevDist )
                {
                  prevDist = dist;

                  if( pMapRange->header.mapEnabled && pMapRange->header.mapId != 0 )
                    closestMapId = pMapRange->header.mapId;
                }
              }


              std::string mapMarkerComment;
              prevDist = 100.f;
              for( auto subRowId = 0; subRowId < 255; ++subRowId )
              {
                auto pMapRow = g_exdData.getRow< Excel::Map >( closestMapId );
                if( !pMapRow )
                  break;

                auto pMarkerRow = g_exdData.getRow< Excel::MapMarker >( pMapRow->data().MapMarker, subRowId );
                if( pMarkerRow )
                {
                  MapInfo mapInfo;
                  mapInfo.sizeFactor = pMapRow->data().Scale;

                  const auto markerX = pMarkerRow->data().PosX;
                  const auto markerY = pMarkerRow->data().PosY;

                  auto entryPosX = mapInfo.toMapCoordinate3D( pos.x, 0 );
                  auto entryPosY = mapInfo.toMapCoordinate3D( pos.z, 0 );

                  auto convMarkerPosX2 = mapInfo.toMapCoordinate2D( markerX, 0 );
                  auto convMarkerPosY2 = mapInfo.toMapCoordinate2D( markerY, 0 );

                  auto dist = Common::Util::distance2D( convMarkerPosX2, convMarkerPosY2, entryPosX, entryPosY );
                  std::string markerPlaceName = std::string( getPlacename( pMarkerRow->data().Name ) );

                  if( dist < prevDist )
                  {
                    prevDist = dist;
                    mapMarkerComment = " " + markerPlaceName + "\n";
                  }
                }
              }
              

              popRangeComment += mapMarkerComment;

              popranges += popRangeComment;
              popranges += "  static constexpr float POPRANGE_" + std::to_string( pEntry->header.InstanceID );
              popranges += "[4] = { ";
              popranges += std::to_string( pos.x ) + "f, " + std::to_string( pos.y ) + "f, " + std::to_string( pos.z ) + "f, ";
              popranges += std::to_string( rot ) + "f ";
              popranges += "}; \n\n";
            }
            else if( pEntry->getType() == eAssetType::EventObject )
            {
              auto pObj = pEntry.get();
              uint32_t id;
              uint32_t instanceId;
              std::string name;
              uint32_t eobjlevelHierachyId = 0;

              auto pEobj = reinterpret_cast< EventObjectEntry* >( pObj );
              id = pEobj->header.BaseId;
              instanceId = pEobj->header.InstanceID;

              eobjlevelHierachyId = pEobj->header.BoundInstanceID;

              if( eobjNameMap.find( pEobj->header.BaseId ) != eobjNameMap.end() )
                name = eobjNameMap.at( pEobj->header.BaseId );

              std::string states = "";
              std::string gimmickName = "";
              bool hasBoundSharedGroup = false;

              if( auto pGObjR = m_sharedGroupMap[ pEobj->header.BoundInstanceID ] )
              {
                hasBoundSharedGroup = true;
                char* dataSection = nullptr;

                auto file = g_gameData->getFile( pGObjR->AssetPath );
                auto sections = file->get_data_sections();
                dataSection = &sections.at( 0 )[ 0 ];
                auto sgbFile = SGB_FILE( &dataSection[ 0 ] );

                auto pos = pGObjR->AssetPath.find_last_of( "/" );

                if( pos != std::string::npos )
                {
                  if( name.empty() )
                  {
                    name = pGObjR->AssetPath.substr( pos + 1 );
                    name = name.substr( 0, name.length() - 4 );
                  }
                  gimmickName = name;
                }

                states = buildStateComment( sgbFile, dataSection, sections.at( 0 ).size() );
                if( !states.empty() )
                {
                  std::cout << states << std::endl;
                }
              }

              // fallback if we cant find timelines by LGB SharedGroupEntry
              if( !hasBoundSharedGroup )
              {
                auto sgbPath = eobjSgbPathMap[ pEobj->header.BaseId ];
                if( !sgbPath.empty() && g_gameData->doesFileExist( sgbPath ) )
                {
                  char* dataSection = nullptr;
                  auto file = g_gameData->getFile( sgbPath );
                  auto sections = file->get_data_sections();
                  dataSection = &sections.at( 0 )[ 0 ];
                  auto sgbFile = SGB_FILE( &dataSection[ 0 ] );

                  auto pos = sgbPath.find_last_of( "/" );

                  if( pos != std::string::npos )
                  {
                    if( name.empty() )
                    {
                      name = sgbPath.substr( pos + 1 );
                      name = name.substr( 0, name.length() - 4 );
                    }
                    gimmickName = name;
                  }

                  states = buildStateComment( sgbFile, dataSection, sections.at( 0 ).size() );
                }
              }

              int state = 4;

              if( eobjNameMap.find( id ) != eobjNameMap.end() )
              {
                name = eobjNameMap[ id ];
                // eraseAllIn is byte-oriented, so keep this set ASCII-only.
                std::string remove = ",_ '()[]-\x1a\x1\x2\x1f\x1\x3.:";
                Common::Util::eraseAllIn( name, remove );
                if( !name.empty() && static_cast< unsigned char >( name[ 0 ] ) < 0x80 )
                  name[ 0 ] = static_cast< char >( std::toupper( static_cast< unsigned char >( name[ 0 ] ) ) );
              }
              if( name.empty() )
                name = "unknown_" + std::to_string( count++ );

              if( id == 2000182 || gimmickName == "sgvf_w_lvd_b0095" )
              {
                state = 5;
                name = "Entrance";
              }

              auto count1 = 0;
              if( nameMap.find( name ) == nameMap.end() )
              {
                nameMap[ name ] = 0;
              }
              else
              {
                nameMap[ name ] = ++nameMap[ name ];
                count1 = nameMap[ name ];
              }

              if( count1 > 0 )
                name = name + "_" + std::to_string( count1 );

              std::string eobjLine;
              eobjLine += "    pEObj = instance.addEObj( \"" + escapeCppString( name ) + "\", " + std::to_string( id ) +
                          ", " + std::to_string( eobjlevelHierachyId ) +
                          ", " + std::to_string( instanceId ) + ", " + std::to_string( state ) +
                          ", " + "{ " + std::to_string( pObj->header.Transformation.Translation.x ) + "f, " + std::to_string( pObj->header.Transformation.Translation.y ) + "f, " + std::to_string( pObj->header.Transformation.Translation.z ) + "f }, " + std::to_string( pObj->header.Transformation.Scale.x ) + "f, "

                          // the rotation inside the sgbs is the inverse of what the game uses
                          + std::to_string( toGameYaw( pObj->header.Transformation.Rotation.y ) ) + "f" + ", " + std::to_string( permissionInv ) + " );\n" + states;

              m_eventObjectStrings.emplace( instanceId, eobjLine );
              m_eventObjectMap.emplace( instanceId, pEobj );
            }
          }
        }
	      Logger::info( "Total Groups {}, Total Entries {}", totalGroups, totalGroupEntries );
      }
     
      // gather dynamic collisions controlled by eobj
      for( const auto& [ instanceId, object ] : m_eventObjectMap )
      {

        if( object->header.BoundInstanceID != 0 )
        {
          auto pBoundGroup = m_sharedGroupMap[ object->header.BoundInstanceID ];
          if( !pBoundGroup )
            continue;

          std::cout << "Found BoundInstanceID " << object->header.BoundInstanceID << " to " << object->header.BaseId << "\n";
          std::cout << "\t " << pBoundGroup->AssetPath << "\n";

          if( auto pSgbFile = g_gameData->getFile( pBoundGroup->AssetPath ) )
          {
            auto sgbFile = SGB_FILE( pSgbFile->access_data_sections().at( 0 ).data() );
            int memberIdx = 0;

            for( const auto& [ layerId, layers ] : sgbFile.layerInstanceObjects )
            {
              for( const auto& instanceObject : layers )
              {
                if( instanceObject->getType() == CollisionBox )
                {
                  auto eobjLineIt = m_eventObjectStrings.find( instanceId );
                  if( eobjLineIt == m_eventObjectStrings.end() )
                    continue;

                  auto& eobjLine = eobjLineIt->second;

                  auto collisionBox = static_cast< CollisionBoxEntry* >( instanceObject.get() );
                  const char* shapeStr = "Unknown";

                  const auto parentScale = toVec3( pBoundGroup->header.Transformation.Scale );
                  const auto parentRotation = toVec3( pBoundGroup->header.Transformation.Rotation );
                  const auto parentTranslation = toVec3( pBoundGroup->header.Transformation.Translation );

                  const auto pos = applyTransform(
                    toVec3( collisionBox->header.Transformation.Translation ),
                    parentScale,
                    parentRotation,
                    parentTranslation );

                  auto colRot = collisionBox->header.Transformation.Rotation;
                  auto colPos = collisionBox->header.Transformation.Translation;
                  auto colScale = collisionBox->header.Transformation.Scale;

                  switch( collisionBox->header.triggerBoxShape )
                  {
                    case TriggerBoxShapeBox:
                    {
                      shapeStr = "Box";
                      const auto rot = composeCollisionRotation( parentRotation, toVec3( collisionBox->header.Transformation.Rotation ) );
                      // SGB stores Transformation.Scale as half-extents; addCollisionBox expects full extents, so multiply by 2
                      const auto box = scaleExtents( toVec3( collisionBox->header.Transformation.Scale ), parentScale );
                      eobjLine += "    pEObj->addCollisionBox( { " +
                                  std::to_string( colPos.x ) + ", " + std::to_string( colPos.y ) + ", " + std::to_string( colPos.z ) + " }, " +
                                  " { " + std::to_string( colRot.x ) + ", " + std::to_string( colRot.y ) + ", " + std::to_string( colRot.z ) + " }, " +
                                  std::to_string( colScale.x ) + ", " + std::to_string( colScale.y ) + ", " + std::to_string( colScale.z ) + " );\n";
                    }
                    break;
                    case TriggerBoxShapeSphere:
                      shapeStr = "Sphere";
                      // todo:
                      // eobjLine += "    pEObj->addCollisionSphere( { " +
                      //             std::to_string( pos.x ) + ", " + std::to_string( pos.y ) + ", " + std::to_string( pos.z ) + " }, " +
                      //             std::to_string( radius ) + " );\n";
                    break;
                    case TriggerBoxShapeCylinder:
                    {
                      shapeStr = "Cylinder";
                      // todo:
                      auto radius = collisionBox->header.Transformation.Scale.x;
                      auto height = collisionBox->header.Transformation.Scale.y;

                      eobjLine += "    pEObj->addCollisionCylinder( { " +
                                  std::to_string( colPos.x ) + ", " + std::to_string( colPos.y ) + ", " + std::to_string( colPos.z ) + " }, " +
                                  std::to_string( radius ) + ", " + std::to_string( height ) + " );\n";
                    }
                    break;
                    case TriggerBoxShapeBoard:
                    {
                      shapeStr = "Board";

                      const auto rot = composeCollisionRotation( parentRotation, toVec3( collisionBox->header.Transformation.Rotation ) );
                      // SGB stores Transformation.Scale as half-extents; addCollisionBox expects full extents, so multiply by 2
                      const auto box = scaleExtents( toVec3( collisionBox->header.Transformation.Scale ), parentScale );
                      eobjLine += "    pEObj->addCollisionBox( { " +
                                  std::to_string( colPos.x ) + ", " + std::to_string( colPos.y ) + ", " + std::to_string( colPos.z ) + " }, " +
                                  " { " + std::to_string( colRot.x ) + ", " + std::to_string( colRot.y ) + ", " + std::to_string( colRot.z ) + " }, " +
                                  std::to_string( colScale.x ) + ", " + std::to_string( colScale.y ) + ", " + std::to_string( colScale.z ) + " );\n";
                    }
                    break;
                    case TriggerBoxShapeMesh:
                      shapeStr = "Mesh";
                    break;
                    case TriggerBoxShapeBoardBothSides:
                      shapeStr = "Board Both Sides";
                    break;
                    default:
                      shapeStr = "Unknown";
                    break;
                  }
                  std::cout << "\t\t " << "- " << instanceObject->header.InstanceID << " CollisionBox Shape:" << shapeStr << "\n";
                  if( shapeStr != "Box" )
                  {
                    std::string output;
                    output += std::string(shapeStr) + "\n";
                    auto scale = instanceObject->header.Transformation.Scale;
                    auto rot = instanceObject->header.Transformation.Rotation;
                    output += "Zone: " + zoneName + "\n";
                    output += "InstanceID " + std::to_string( instanceObject->header.InstanceID ) + "\n";
                    output += "Pos: " + std::to_string( pos.x ) + " " + std::to_string( pos.y ) + " " + std::to_string( pos.z ) + "\n";
                    output += "Scale: " + std::to_string( scale.x ) + " " + std::to_string( scale.y ) + " " + std::to_string( scale.z ) + "\n";
                    output += "Rot: " + std::to_string( rot.x ) + " " + std::to_string( rot.y ) + " " + std::to_string( rot.z ) + "\n\n";

                    std::ofstream of;
                    of.open( "collision.txt", std::ios_base::app );

                    of << output;
                    of.close();
                  }
                }
              }
            }

            if( !sgbFile.timelines.empty() )
              std::cout << "\t\tTimelines: " << "\n";
            for( auto& timeline : sgbFile.timelines )
            {


              std::cout << "\t\t-- " << timeline.MemberID << " - " << sgbFile.timelineNames[ memberIdx ] << "\n";
              const char* collisionStateStr = "Unknown";
              switch( timeline.CollisionState )
              {
                case eTimelineCollisionState::NoChange:
                  collisionStateStr = "No Change";
                  break;
                case eTimelineCollisionState::On:
                  collisionStateStr = "On";
                  break;
                case eTimelineCollisionState::Off:
                  collisionStateStr = "Off";
                  break;
              }
              std::cout << "\t\t\t-- CollisionState:" << collisionStateStr << "\n";

              ++memberIdx;
            }
          }
        }
      }

      // append all strings to the main eobj string
      for( auto [ id, str ] : m_eventObjectStrings )
        eobjects += str + "\n";

      Logger::info( "Exported {} in {} seconds", zoneName, 
                std::chrono::duration_cast< std::chrono::seconds >(
                  std::chrono::system_clock::now() - entryStartTime ).count() );
    }
    catch( std::exception& e )
    {
      Logger::error( "{}", e.what() );
    }

    std::ifstream t;
    if( entry.type == 7 )
    {
      t = std::ifstream ( "questbattle.tmpl" );
    }
    else
      t = std::ifstream ( "instance.tmpl" );

    std::string instanceTpl( ( std::istreambuf_iterator< char >( t ) ),
                             std::istreambuf_iterator< char >() );

    auto result = std::regex_replace( instanceTpl, std::regex( "\\INSTANCE_NAME" ), entry.name );
    result = std::regex_replace( result, std::regex( "\\INSTANCE_ID" ), std::to_string( entry.id ) );
    result = std::regex_replace( result, std::regex( "\\EOBJ_INIT" ), eobjects );
    result = std::regex_replace( result, std::regex( "\\POPRANGE" ), popranges );

    if( entry.type == 7 )
    {
      if( entry.id > 200 )
        continue;

      auto qb = g_exdData.getRow< Excel::QuestBattle >( entry.id );
      if( !qb )
        continue;

      std::string instruction;
      for( int i = 0; i < 100; ++i )
      {
        if( qb->getString( qb->data().Define[i].DefineName ).empty() )
          continue;
        instruction += "  static constexpr auto " + qb->getString( qb->data().Define[i].DefineName ) + " = " +
                       std::to_string( qb->data().Define[i].DefineValue ) + ";\n";
      }

      result = std::regex_replace( result, std::regex( "\\SCRIPT_INSTRUCTIONS" ), instruction );
    }

    std::string subdir = "";

    auto subdirIt = instanceContentTypeMap.find( entry.type );
    if( subdirIt != instanceContentTypeMap.end() )
      subdir = subdirIt->second + "/";

    fs::path outDir( "instances/" + subdir );
    fs::create_directories( outDir );

    std::ofstream outH( outDir.string() + entry.name + ".cpp" );
    outH << result;
    outH.close();

  }

  Logger::info( "Finished all tasks in {} seconds", 
            std::chrono::duration_cast< std::chrono::seconds >( std::chrono::system_clock::now() - startTime ).count() );

  if( g_gameData )
    delete g_gameData;
  return 0;
}
