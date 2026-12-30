#include "PlayerMinimal.h"

#include <Common.h>
#include <Exd/ExdData.h>

#include <Database/DatabaseDef.h>

#include <nlohmann/json.hpp>
#include <stdexcept>

extern Sapphire::Data::ExdData g_exdData;

namespace Sapphire::Api {

using namespace Common;

// player constructor
PlayerMinimal::PlayerMinimal() :
  m_characterId( 0 )
{


}

// load player from the db
// TODO change void CPlayer::load to bool, we want to know if something went wrong
void PlayerMinimal::load( uint64_t charId )
{

  auto res = g_charaDb.query( Db::ZoneDbStatements::CHARA_SEL_MINIMAL, charId );

  if( !res || !res->next() )
    return;

  m_characterId = charId;
  m_id = res->getUInt( "EntityId" );

  memset( m_name, 0, 32 );

  strcpy( m_name, res->getString( "Name" ).c_str() );

  auto customize = res->getBlobVector( "Customize" );
  memcpy( ( char* ) m_look, customize.data(), customize.size() );
  for( int32_t i = 0; i < 26; i++ )
  {
    m_lookMap[ i ] = m_look[ i ];
  }

  auto modelEquip = res->getBlobVector( "ModelEquip" );
  memcpy( ( char* ) m_modelEquip, modelEquip.data(), modelEquip.size() );

  m_modelMainWeapon = res->getUInt64( "ModelMainWeapon" );
  m_modelSubWeapon = res->getUInt64( "ModelSubWeapon" );
  m_equipDisplayFlags = res->getUInt8( "EquipDisplayFlags" );


  setBirthDay( res->getUInt8( "BirthDay" ), res->getUInt8( "BirthMonth" ) );
  m_guardianDeity = res->getUInt8( "GuardianDeity" );
  m_class = res->getUInt8( "Class" );
  m_territoryTypeId = res->getUInt16( "TerritoryType" );

  res.reset();

  // SELECT ClassIdx, Exp, Lvl
  auto resClass = g_charaDb.query( Db::ZoneDbStatements::CHARA_CLASS_SEL, m_characterId );
  if( !resClass )
    return;

  while( resClass->next() )
  {
    auto classIdx = resClass->getUInt( 1 );
    auto lvl = resClass->getUInt( 3 );

    m_classMap[ classIdx ] = lvl;
    m_classLevel = getClassLevel();
  }
}

std::string PlayerMinimal::getInfoJson()
{
  auto payload = nlohmann::json();
  auto& c = payload["content"];

  // DisplayName
  c.push_back( getName() );

  // class levels
  auto levelsArray = nlohmann::json();
  for( int i = 0; i < Common::ARRSIZE_CLASSJOB; ++i )
  {
    // these must be strings
    levelsArray.push_back( std::to_string( m_classMap[ i ] ) );
  }

  // ClassLv
  c.push_back( levelsArray );

  // Race
  c.push_back( "0" );
  // Tribe
  c.push_back( "0" );
  // Sex
  c.push_back( "0" );

  // BirthMonth
  c.push_back( std::to_string( getBirthMonth() ) );
  // Birthday
  c.push_back( std::to_string( getBirthDay() ) );
  // GuardianDeity
  c.push_back( std::to_string( getGuardianDeity() ) );

  // Class
  c.push_back( std::to_string( m_class ) );

  // ZoneId
  c.push_back( "0" );

  // TerritoryType
  c.push_back( std::to_string( getZoneId() ) );

  // ContentFinderCondition
  //c.push_back( "0" );

  // look map
  auto lookArray = nlohmann::json();
  for( auto& it : m_lookMap )
  {
    lookArray.push_back( std::to_string( it.second ) );
  }
  // Customize
  c.push_back( lookArray );

  // ModelMainWeapon
  c.push_back( std::to_string( m_modelMainWeapon ) );
  // ModelSubWeapon
  c.push_back( std::to_string( m_modelSubWeapon ) );

  // model
  auto modelArray = nlohmann::json();
  for( auto i : m_modelEquip )
  {
    modelArray.push_back( std::to_string( i ) );
  }
  // ModelEquip
  c.push_back( modelArray );

  // MainWeapon
  c.push_back( "1" );
  // SubWeapon
  c.push_back( "0" );
  // JobStone
  c.push_back( "0" );

  // RemakeFlag
  c.push_back( "0" );

  // ConfigFlags
  c.push_back( std::to_string( m_equipDisplayFlags ) );

  // Voice
  c.push_back( "0" );
  // WorldName
  c.push_back( "" );
  // LoginStatus
  c.push_back( "0" );
  // IsOutTerritory
  //c.push_back( "0" );


  payload["classname"] = "ClientSelectData";
  payload["classid"] = 116;

  return payload.dump();
}

uint8_t PlayerMinimal::getClassLevel()
{
  uint8_t classJobIndex = g_exdData.getRow< Excel::ClassJob >( m_class )->data().WorkIndex;
  return static_cast< uint8_t >( m_classMap[ classJobIndex ] );
}

void PlayerMinimal::saveAsNew( Db::Transaction& tx )
{
  std::vector< uint8_t > customize( 26 );
  std::vector< uint8_t > howTo( Common::ARRSIZE_HOWTO );
  std::vector< uint8_t > aetherytes( Common::ARRSIZE_AETHERYTES );
  std::vector< uint8_t > discovery( Common::ARRSIZE_DISCOVERY );
  std::vector< uint8_t > questComplete( Common::ARRSIZE_QUESTCOMPLETE );
  std::vector< uint8_t > unlocks( Common::ARRSIZE_UNLOCKS );
  std::vector< uint8_t > mountGuide( Common::ARRSIZE_MOUNTS );
  std::vector< uint8_t > orchestrion( Common::ARRSIZE_ORCHESTRION );
  std::vector< uint8_t > modelEquip( 40 );
  std::vector< uint8_t > questTracking8( 10 );
  std::vector< uint8_t > monsterNote( sizeof( Common::HuntingLogEntry ) );
  std::vector< int16_t > questTracking = { -1, -1, -1, -1, -1 };

  memset( questComplete.data(), 0, questComplete.size() );

  memcpy( questTracking8.data(), questTracking.data(), questTracking8.size() );

  for( uint32_t i = 0; i < m_lookMap.size(); i++ )
  {
    customize.at( i ) = m_lookMap[ i ];
  }

  uint32_t equipModel[10];
  memset( equipModel, 0, 40 );

  uint32_t startZone;
  float x, y, z, o;
  int32_t startTown = 0;
  int32_t homePoint = 0;

  switch( static_cast< Sapphire::Common::ClassJob >( m_class ) )
  {
    case Sapphire::Common::ClassJob::Conjurer:
    case Sapphire::Common::ClassJob::Lancer:
    case Sapphire::Common::ClassJob::Archer:
      x = 127.0f;
      y = -13.0f;
      z = 147.0f;
      o = -2.1f;
      startZone = 183;
      startTown = 2;
      homePoint = 2;
      break;

    case Sapphire::Common::ClassJob::Marauder:
    case Sapphire::Common::ClassJob::Arcanist:
      x = -53.0f;
      y = 18.0f;
      z = 0.0f;
      o = 1.5f;
      startTown = 1;
      startZone = 181;
      homePoint = 8;
      break;

    case Sapphire::Common::ClassJob::Thaumaturge:
    case Sapphire::Common::ClassJob::Pugilist:
    case Sapphire::Common::ClassJob::Gladiator:
      x = 42.0f;
      y = 4.0f;
      z = -157.6f;
      o = -0.3f;
      startTown = 3;
      startZone = 182;
      homePoint = 9;
      break;

    default:
      throw std::runtime_error( "Invalid starting class" );
  }

  auto classJobInfo = g_exdData.getRow< Excel::ClassJob >( m_class );
  auto raceInfo = g_exdData.getRow< Excel::Race >( customize[ CharaLook::Race ] );
  const auto gender = customize[ CharaLook::Gender ];
  if( !classJobInfo || !raceInfo || gender > 1 )
    throw std::runtime_error( "Missing character creation data" );

  const auto weaponId = classJobInfo->data().InitWeapon[ 0 ];
  const auto body = raceInfo->data().Body[ gender ];
  const auto hands = raceInfo->data().Hand[ gender ];
  const auto legs = raceInfo->data().Leg[ gender ];
  const auto feet = raceInfo->data().Foot[ gender ];

  auto mainWeaponInfo = g_exdData.getRow< Excel::Item >( weaponId );
  auto bodyInfo = g_exdData.getRow< Excel::Item >( body );
  auto handsInfo = g_exdData.getRow< Excel::Item >( hands );
  auto legsInfo = g_exdData.getRow< Excel::Item >( legs );
  auto feetInfo = g_exdData.getRow< Excel::Item >( feet );
  if( !mainWeaponInfo || !bodyInfo || !handsInfo || !legsInfo || !feetInfo )
    throw std::runtime_error( "Missing starter equipment data" );

  uint64_t modelMainWeapon = mainWeaponInfo->data().ModelId;

  equipModel[ GearModelSlot::ModelBody ] = static_cast< uint32_t >( bodyInfo->data().ModelId );
  equipModel[ GearModelSlot::ModelHands ] = static_cast< uint32_t >( handsInfo->data().ModelId );
  equipModel[ GearModelSlot::ModelLegs ] = static_cast< uint32_t >( legsInfo->data().ModelId );
  equipModel[ GearModelSlot::ModelFeet ] = static_cast< uint32_t >( feetInfo->data().ModelId );

  memcpy( modelEquip.data(), equipModel, modelEquip.size() );
  tx.execute( Db::CHARA_INS, m_accountId, m_characterId, m_id, m_name, 100, 100,
              customize, m_voice, 1, startZone, x, y, z, o, modelEquip,
              1, m_guardianDeity, m_birthDay, m_birthMonth, m_class, 1, m_class,
              homePoint, startTown, discovery, howTo, questComplete, unlocks, questTracking8,
              aetherytes, m_gmRank, mountGuide, orchestrion, modelMainWeapon );

  using Bytes = std::vector< uint8_t >;
  tx.execute( Db::CHARA_CLASS_INS, m_characterId, classJobInfo->data().WorkIndex,
              0, 1, Bytes( Common::ARRSIZE_BORROWACTION * 4 ) );
  tx.execute( Db::CHARA_SEARCHINFO_INS, m_characterId );

  const Bytes emptyList( 1600 );
  tx.execute( Db::CHARA_FRIENDLIST_INS, m_characterId, emptyList, emptyList );
  tx.execute( Db::CHARA_BLACKLIST_INS, m_characterId, emptyList );
  tx.execute( Db::CHARA_ACHIEV_INS, m_characterId, Bytes( 2048 / 8 ), Bytes( 8 ), Bytes( 5 * 4 ) );

  for( auto slot : { InventoryType::Bag0, InventoryType::Bag1, InventoryType::Bag2, InventoryType::Bag3,
                     InventoryType::ArmoryOff, InventoryType::ArmoryHead, InventoryType::ArmoryBody,
                     InventoryType::ArmoryHand, InventoryType::ArmoryWaist, InventoryType::ArmoryLegs,
                     InventoryType::ArmoryFeet, InventoryType::ArmoryNeck, InventoryType::ArmoryEar,
                     InventoryType::ArmoryWrist, InventoryType::ArmoryRing, InventoryType::ArmoryMain,
                     InventoryType::ArmorySoulCrystal, InventoryType::Crystal } )
    tx.execute( Db::CHARA_ITEMINV_INS, m_characterId, slot );
  tx.execute( Db::CHARA_CURRENCYINV_INS, m_characterId );

  static_assert( Common::ARRSIZE_MONSTERNOTE == 12, "CHARA_MONSTERNOTE_INS binds one blob per category" );
  tx.execute( Db::CHARA_MONSTERNOTE_INS, m_characterId,
              monsterNote, monsterNote, monsterNote, monsterNote,
              monsterNote, monsterNote, monsterNote, monsterNote,
              monsterNote, monsterNote, monsterNote, monsterNote );

  auto addItem = [&]( uint32_t itemId )
  {
    tx.execute( "INSERT INTO uniqueiddata (IdName) VALUES ('NOT_SET')" );
    const auto uid = tx.lastInsertId();
    tx.execute( Db::CHARA_ITEMGLOBAL_INS, m_characterId, uid, itemId, 1 );
    return uid;
  };

  const auto weaponUid = addItem( weaponId );
  const auto bodyUid = addItem( body );
  const auto handsUid = addItem( hands );
  const auto legsUid = addItem( legs );
  const auto feetUid = addItem( feet );
  tx.execute( Db::CHARA_STARTING_GEAR_INS, m_characterId, InventoryType::GearSet0,
              weaponUid, bodyUid, handsUid, legsUid, feetUid );
}
}
