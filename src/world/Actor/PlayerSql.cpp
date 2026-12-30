#include <set>

#include <Common.h>
#include <Logging/Logger.h>
#include <Exd/ExdData.h>
#include <Database/DatabaseDef.h>
#include <Service.h>
#include <type_traits>

#include "Network/PacketWrappers/PlayerSetupPacket.h"

#include "Manager/TerritoryMgr.h"
#include "Inventory/Item.h"
#include "Inventory/ItemContainer.h"
#include "Manager/ItemMgr.h"
#include "Quest/Quest.h"

#include "WorldServer.h"

using namespace Sapphire;
using namespace Sapphire::Entity;
using namespace Sapphire::Common;
using namespace Sapphire::Network::Packets;
using namespace Sapphire::Network::Packets::WorldPackets::Server;
using namespace Sapphire::World::Manager;

bool Player::loadFromDb( uint64_t characterId )
{
  m_characterId = characterId;

  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  auto res = db.query( Db::ZoneDbStatements::CHARA_SEL, characterId );

  if( !res || !res->next() )
    return false;

  m_id = res->getUInt( "EntityId" );

  auto name = res->getString( "Name" );
  std::strncpy( m_name, name.c_str(), sizeof( m_name ) - 1 );
  m_name[ sizeof( m_name ) - 1 ] = '\0';

  auto zoneId = res->getUInt( "TerritoryType" );
  m_territoryId = res->getUInt( "TerritoryId" );
  m_prevTerritoryTypeId = res->getUInt( "OTerritoryType" );
  m_prevTerritoryId = res->getUInt( "OTerritoryId" );

  // Position
  m_pos.x = res->getFloat( "PosX" );
  m_pos.y = res->getFloat( "PosY" );
  m_pos.z = res->getFloat( "PosZ" );
  setRot( res->getFloat( "PosR" ) );

  m_prevPos.x = res->getFloat( "OPosX" );
  m_prevPos.y = res->getFloat( "OPosY" );
  m_prevPos.z = res->getFloat( "OPosZ" );
  m_prevRot = res->getFloat( "OPosR" );

  m_territoryTypeId = zoneId;

  // Model
  auto custom = res->getBlobVector( "Customize" );
  const auto copyLen = std::min( custom.size(), sizeof( m_customize ) );
  std::memcpy( m_customize, custom.data(), copyLen );
  if( custom.size() != sizeof( m_customize ) )
    Logger::error( "Invalid Customize blob size for character#{}", m_characterId );

  m_modelMainWeapon = res->getUInt64( "ModelMainWeapon" );

  auto modelEq = res->getBlobVector( "ModelEquip" );
  memcpy( reinterpret_cast< char* >( m_modelEquip ), modelEq.data(), modelEq.size() );

  // Minimal info

  m_guardianDeity = res->getUInt8( "GuardianDeity" );
  m_birthDay = res->getUInt8( "BirthDay" );
  m_birthMonth = res->getUInt8( "BirthMonth" );
  m_status = static_cast< ActorStatus >( res->getUInt( "Status" ) );
  m_emoteMode = res->getUInt( "EmoteModeType" );

  m_activeTitle = res->getUInt16( "ActiveTitle" );

  m_class = static_cast< ClassJob >( res->getUInt( "Class" ) );
  m_homePoint = res->getUInt8( "Homepoint" );
  m_firstClass = static_cast< ClassJob >( res->getUInt( "FirstClass" ) );

  // Additional data
  m_voice = res->getUInt8( "Voice" );
  m_startTown = res->getUInt8( "StartTown" );
  m_playTime = res->getUInt( "TotalPlayTime" );

  m_bNewGame = res->getBoolean( "IsNewGame" );
  m_bNewAdventurer = res->getBoolean( "IsNewAdventurer" );
  m_openingSequence = res->getUInt8( "OpeningSequence" );

  // check if opening sequence should be skipped
  auto& server = Common::Service< World::WorldServer >::ref();
  auto skipOpening = server.getConfig().skipOpening;
  if( m_openingSequence < 2 && skipOpening )
    m_openingSequence = 2;

  m_gc = res->getUInt8( "GrandCompany" );
  m_cfPenaltyUntil = res->getUInt( "CFPenaltyUntil" );
  m_activeTitle = res->getUInt16( "ActiveTitle" );

  m_gmRank = res->getUInt8( "GMRank" );

  m_equippedMannequin = res->getUInt8( "EquippedMannequin" );

  m_configFlags = res->getUInt8( "EquipDisplayFlags" );

  m_pose = res->getUInt8( "Pose" );

  // Blobs

  auto howTo = res->getBlobVector( "HowTo" );
  memcpy( reinterpret_cast< char* >( m_howTo.data() ), howTo.data(), howTo.size() );

  auto questCompleteFlags = res->getBlobVector( "QuestCompleteFlags" );
  memcpy( reinterpret_cast< char* >( m_questCompleteFlags.data() ), questCompleteFlags.data(), questCompleteFlags.size() );

  auto questTracking = res->getBlobVector( "QuestTracking" );
  memcpy( reinterpret_cast< char* >( m_questTracking.data() ), questTracking.data(), questTracking.size() );

  auto aetheryte = res->getBlobVector( "Aetheryte" );
  memcpy( reinterpret_cast< char* >( m_aetheryte.data() ), aetheryte.data(), aetheryte.size() );

  auto unlocks = res->getBlobVector( "Unlocks" );
  memcpy( reinterpret_cast< char* >( m_unlocks.data() ), unlocks.data(), unlocks.size() );

  auto discovery = res->getBlobVector( "Discovery" );
  memcpy( reinterpret_cast< char* >( m_discovery.data() ), discovery.data(), discovery.size() );

  auto titleList = res->getBlobVector( "TitleList" );
  memcpy( reinterpret_cast< char* >( m_titleList.data() ), titleList.data(), titleList.size() );

  auto minionGuide = res->getBlobVector( "Minions" );
  memcpy( reinterpret_cast< char* >( m_minionGuide.data() ), minionGuide.data(), minionGuide.size() );

  auto mountGuide = res->getBlobVector( "Mounts" );
  memcpy( reinterpret_cast< char* >( m_mountGuide.data() ), mountGuide.data(), mountGuide.size() );

  auto orchestrion = res->getBlobVector( "Orchestrion" );
  memcpy( reinterpret_cast< char* >( m_orchestrion.data() ), orchestrion.data(), orchestrion.size() );

  auto gcRank = res->getBlobVector( "GrandCompanyRank" );
  memcpy( m_gcRank.data(), gcRank.data(), gcRank.size() );

  // Stats
  m_hp = res->getUInt( "Hp" );
  m_mp = res->getUInt( "Mp" );
  m_tp = res->getUInt( "Tp" );
  m_mount = res->getUInt8( "Mount" );
  res.reset();

  if( !loadActiveQuests() || !loadClassData() || !loadSearchInfo() || !loadHuntingLog() || !loadFriendList() || !loadBlacklist() || !loadAchievements() )
  {
    Logger::error( "chara#{0} data corrupt!", m_characterId );
  }

  initInventory();

  m_maxHp = getMaxHp();
  m_maxMp = getMaxMp();

  m_modelSubWeapon = 0;
  m_lastTickTime = 0;

  calculateStats();

  if( m_bNewGame )
  {
    m_bNewGame = false;
    m_hp = getMaxHp();
    m_mp = getMaxMp();
    m_tp = 1000;
  }

  if( m_hp == 0 )
    m_status = ActorStatus::Dead;

  syncLastDBWrite();

  return true;
}

bool Player::loadActiveQuests()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  auto res = db.query( Db::ZoneDbStatements::CHARA_SEL_QUEST, m_characterId );
  if( !res )
    return false;

  for( size_t idx = 0; idx < 30; ++ idx )
    m_quests[ idx ] = World::Quest();

  while( res->next() )
  {
    auto slotId = res->getUInt8( 2 );
    if( slotId >= m_quests.size() )
      continue;

    auto quest = World::Quest( res->getUInt16( 3 ), res->getUInt8( 4 ), res->getUInt8( 5 ) );
    quest.setUI8A( res->getUInt8( 6 ) );
    quest.setUI8B( res->getUInt8( 7 ) );
    quest.setUI8C( res->getUInt8( 8 ) );
    quest.setUI8D( res->getUInt8( 9 ) );
    quest.setUI8E( res->getUInt8( 10 ) );
    quest.setUI8F( res->getUInt8( 11 ) );
    m_quests[ slotId ] = quest;
  }

  return true;

}

bool Player::loadAchievements()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  auto res = db.query( Db::ZoneDbStatements::CHARA_ACHIEV_SEL, m_characterId );
  if( !res )
    return false;

  while( res->next() )
  {
    auto unlock = res->getBlobVector( "UnlockList" );
    auto progressData = res->getBlobVector( "ProgressData" );
    auto history = res->getBlobVector( "HistoryList" );

    // todo: throw this in util (used in LS etc)
    auto func = []( std::unordered_map< uint32_t, uint32_t >& outData, std::vector< char >& inData )
    {
      if( !inData.empty() )
      {
        size_t entryCount = inData.size() / sizeof( uint32_t );
        

        for( auto i = 0; i < entryCount; ++i )
        {
          auto key = *reinterpret_cast< const uint32_t* >( &inData[ i * 4 ] );
          i += 1;
          auto val = *reinterpret_cast< const uint32_t* >( &inData[ i * 4 ] );
          outData[ key ] = val;
        }
      }
    };

    std::unordered_map< uint32_t, uint32_t > progressMap;
    func( progressMap, progressData );
    
    memcpy( reinterpret_cast< char* >( m_achievementData.unlockList.data() ), unlock.data(), unlock.size() );
    m_achievementData.progressData = progressMap;
    memcpy( reinterpret_cast< char* >( m_achievementData.history.data() ), history.data(), history.size() );
  }

  return true;
}

bool Player::loadClassData()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  // ClassIdx, Exp, Lvl, BorrowAction
  auto res = db.query( Db::ZoneDbStatements::CHARA_CLASS_SEL, m_characterId );
  if( !res )
    return false;

  while( res->next() )
  {
    auto index = res->getUInt16( 1 );
    if( index >= m_classArray.size() || index >= m_expArray.size() || index >= m_borrowActions.size() )
      continue;

    auto exp = res->getUInt( 2 );
    auto lvl = res->getUInt8( 3 );
    auto borrowAction = res->getBlobVector( "BorrowAction" );

    m_classArray[ index ] = lvl;
    m_expArray[ index ] = exp;
    std::memcpy( m_borrowActions[ index ].data(), borrowAction.data(), std::min( borrowAction.size(), m_borrowActions[ index ].size() ) );
  }

  return true;
}

bool Player::loadSearchInfo()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  auto res = db.query( Db::ZoneDbStatements::CHARA_SEL_SEARCHINFO, m_characterId );

  if( !res || !res->next() )
  {
    Logger::error( "Failed to load search info for character#{}", m_characterId );
    return false;
  }

  m_searchSelectClass = res->getUInt8( 2 );
  m_searchSelectRegion = res->getUInt8( 3 );

  // todo: internally use an std::string instead of a char[]
  auto searchMessage = res->getString( 4 );
  std::memset( m_searchMessage, 0, sizeof( m_searchMessage ) );
  std::copy_n( searchMessage.data(), std::min( searchMessage.size(), sizeof( m_searchMessage ) - 1 ), m_searchMessage );

  return true;
}


bool Player::loadHuntingLog()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  auto res = db.query( Db::ZoneDbStatements::CHARA_MONSTERNOTE_SEL, m_characterId );

  if( !res || !res->next() )
  {
    Logger::error( "Failed to load hunting log data for character#{}", m_characterId );
    return false;
  }

  for( auto i = 0; i < 12; ++i )
  {
    std::string catStr = fmt::format( "Category_{}", i );
    auto cat = res->getBlobVector( catStr );
    m_huntingLogEntries[i].rank = cat[0];
    memcpy( reinterpret_cast< char* >( m_huntingLogEntries[i].entries ), cat.data() + 1, cat.size() - 1 );
  }
  return true;
}

void Player::updateSql()
{
  ////// Update player data
  updateDbChara();

  ////// Searchinfo
  updateDbSearchInfo();

  ////// QUESTS
  updateDbAllQuests();

  ////// Class
  updateDbClass();

  ////// MonterNote
  updateDbMonsterNote();

  ////// FriendList
  updateDbFriendList();

  ////// Blacklist
  updateDbBlacklist();

  ////// Achievement
  updateDbAchievement();

  ///// Store last write
  syncLastDBWrite();
}

void Player::updateDbChara() const
{
  auto& db = Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  /*"Hp 1, Mp 2, Tp 3, Gp 4, Mode 5, Mount 6, InvincibleGM 7, Voice 8, "
  "Customize 9, ModelMainWeapon 10, ModelSubWeapon 11, ModelSystemWeapon 12, "
  "ModelEquip 13, EmoteModeType 14, Language 15, IsNewGame 16, IsNewAdventurer 17, "
  "TerritoryType 18, TerritoryId 19, PosX 20, PosY 21, PosZ 22, PosR 23, "
  "OTerritoryType 24, OTerritoryId 25, OPosX 26, OPosY 27, OPosZ 28, OPosR 29, "
  "Class 30, Status 31, TotalPlayTime 32, HomePoint 33, FavoritePoint 34, RestPoint 35, "
  "ActiveTitle 36, TitleList 37, Achievement 38, Aetheryte 39, HowTo 40, Minions 41, Mounts 42, Orchestrion 43, "
  "EquippedMannequin 44, ConfigFlags 45, QuestCompleteFlags 46, OpeningSequence 47, "
  "QuestTracking 48, GrandCompany 49, GrandCompanyRank 50, Discovery 51, GMRank 52, Unlocks 53, "
  "CFPenaltyUntil 54, Pose 55"*/

  std::vector< uint8_t > customVec( sizeof( m_customize ) );
  std::memcpy( customVec.data(), m_customize, sizeof( m_customize ) );

  std::vector< uint8_t > modelVec( sizeof( m_modelEquip ) );
  std::memcpy( modelVec.data(), m_modelEquip, sizeof( m_modelEquip ) );

  std::vector< uint8_t > titleListVec( sizeof( m_titleList ) );
  std::memcpy( titleListVec.data(), m_titleList.data(), m_titleList.size() );

  std::vector< uint8_t > aetheryteVec( m_aetheryte.size() );
  std::memcpy( aetheryteVec.data(), m_aetheryte.data(), m_aetheryte.size() );

  std::vector< uint8_t > howToVec( sizeof( m_howTo ) );
  std::memcpy( howToVec.data(), m_howTo.data(), m_howTo.size() );

  std::vector< uint8_t > minionsVec( sizeof( m_minionGuide ) );
  std::memcpy( minionsVec.data(), m_minionGuide.data(), m_minionGuide.size() );

  std::vector< uint8_t > mountsVec( sizeof( m_mountGuide ) );
  std::memcpy( mountsVec.data(), m_mountGuide.data(), m_mountGuide.size() );

  std::vector< uint8_t > orchestrionVec( m_orchestrion.size() );
  std::memcpy( orchestrionVec.data(), m_orchestrion.data(), m_orchestrion.size() );

  std::vector< uint8_t > questCompleteVec( m_questCompleteFlags.size() );
  std::memcpy( questCompleteVec.data(), m_questCompleteFlags.data(), m_questCompleteFlags.size() );

  std::vector< uint8_t > questTrackerVec( sizeof( m_questTracking ) );
  std::memcpy( questTrackerVec.data(), m_questTracking.data(), sizeof( m_questTracking ) );

  std::vector< uint8_t > discoveryVec( m_discovery.size() );
  std::memcpy( discoveryVec.data(), m_discovery.data(), m_discovery.size() );

  std::vector< uint8_t > unlockVec( m_unlocks.size() );
  std::memcpy( unlockVec.data(), m_unlocks.data(), m_unlocks.size() );

  db.execute( Db::CHARA_UP,
              getHp(), // 1
              getMp(), // 2
              getTp(), // 3 TP
              0, // 4 GP
              0, // 5 Mode
              m_mount, // 6 Mount
              0, // 7 InvicibleGM
              m_voice, // 8
              std::move( customVec ), // 9 Customize
              m_modelMainWeapon, // 10
              m_modelSubWeapon, // 11
              m_modelSystemWeapon, // 12
              std::move( modelVec ), // 13 ModelEquip
              m_emoteMode, // 14 EmodeModeType
              0, // 15 Language
              m_bNewGame, // 16
              m_bNewAdventurer, // 17
              m_territoryTypeId, // 18 TerritoryType
              m_territoryId, // 19 TerritoryId
              m_pos.x, // 20
              m_pos.y, // 21
              m_pos.z, // 22
              getRot(), // 23
              m_prevTerritoryTypeId, // 24 OTerritoryType
              m_prevTerritoryId, // 25 OTerritoryId
              m_prevPos.x, // 26
              m_prevPos.y, // 27
              m_prevPos.z, // 28
              m_prevRot, // 29
              static_cast< uint8_t >( getClass() ), // 30
              static_cast< uint8_t >( getStatus() ), // 31
              m_playTime, // 32
              m_homePoint, // 33
              std::vector< uint8_t >{ 0, 0, 0 }, // 34 FavoritePoint
              0, // 35 RestPoint
              m_activeTitle, // 36 ActiveTitle
              std::move( titleListVec ), // 37
              std::move( aetheryteVec ), // 38
              std::move( howToVec ), // 39
              std::move( minionsVec ), // 40
              std::move( mountsVec ), // 41
              std::move( orchestrionVec ), // 42
              m_equippedMannequin, // 43 EquippedMannequin
              0, // 44 DisplayFlags
              std::move( questCompleteVec ), // 45
              m_openingSequence, // 46
              std::move( questTrackerVec ), // 47
              m_gc, // 48
              std::vector< uint8_t >{ m_gcRank[ 0 ], m_gcRank[ 1 ], m_gcRank[ 2 ] }, // 49 GrandCompanyRank
              std::move( discoveryVec ), // 50
              m_gmRank, // 51
              m_configFlags, // 52
              std::move( unlockVec ), // 53
              m_cfPenaltyUntil, // 54
              m_pose, // 55
              m_characterId // 56
  );
}

void Player::updateDbClass() const
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  auto& exdData = Common::Service< Data::ExdData >::ref();
  uint8_t classJobIndex = exdData.getRow< Excel::ClassJob >( static_cast<uint8_t>( getClass() ) )->data().WorkIndex;
  auto& borrowAction = m_borrowActions[ classJobIndex ];

  //Exp = ?, Lvl = ?, BorrowAction = ? WHERE CharacterId = ? AND ClassIdx = ?
  std::vector< uint8_t > borrowActionVec( borrowAction.size() * 4 );
  std::memcpy( borrowActionVec.data(), borrowAction.data(), borrowAction.size() * 4 );

  db.execute( Db::CHARA_CLASS_UP,
              getCurrentExp(),
              getLevel(),
              std::move( borrowActionVec ),
              m_characterId,
              classJobIndex );
}

void Player::updateDbMonsterNote()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  // Category_0-11
  std::array< std::vector< uint8_t >, Common::ARRSIZE_MONSTERNOTE > categories;
  for( size_t i = 0; i < categories.size(); ++i )
  {
    auto& vector = categories[ i ];
    vector.resize( 41 );
    vector[ 0 ] = m_huntingLogEntries[ i ].rank;

    std::memcpy( &vector[ 1 ], reinterpret_cast< uint8_t* >( m_huntingLogEntries[ i ].entries ), 40 );
  }

  db.execute( Db::CHARA_MONSTERNOTE_UP,
              std::move( categories[ 0 ] ), // Category_0
              std::move( categories[ 1 ] ),
              std::move( categories[ 2 ] ),
              std::move( categories[ 3 ] ),
              std::move( categories[ 4 ] ),
              std::move( categories[ 5 ] ),
              std::move( categories[ 6 ] ),
              std::move( categories[ 7 ] ),
              std::move( categories[ 8 ] ),
              std::move( categories[ 9 ] ),
              std::move( categories[ 10 ] ),
              std::move( categories[ 11 ] ), // Category_11
              m_characterId );
}

void Player::updateDbFriendList()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();

  std::vector< uint8_t > friendIds( 1600 );
  std::vector< uint8_t > inviteIds( 1600 );

  std::memcpy( friendIds.data(), m_friendList.data(), 1600 );
  std::memcpy( inviteIds.data(), m_friendInviteList.data(), 1600 );

  db.execute( Db::CHARA_FRIENDLIST_UP, std::move( friendIds ), std::move( inviteIds ), m_characterId );
}


void Player::updateDbBlacklist()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();

  std::vector< uint8_t > blIds( 1600 );

  std::memcpy( blIds.data(), m_blacklist.data(), 1600 );

  db.execute( Db::CHARA_BLACKLIST_UP, std::move( blIds ), m_characterId );
}

void Player::updateDbAchievement()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();

  std::vector< uint32_t > flattenMap;
  flattenMap.reserve( m_achievementData.progressData.size() * 2 );
  for( const auto& [ key, val ] : m_achievementData.progressData )
  {
    flattenMap.push_back( key );
    flattenMap.push_back( val );
  }

  std::vector< uint8_t > unlockList( sizeof( uint8_t ) * m_achievementData.unlockList.size() );
  std::vector< uint8_t > progressList( sizeof( uint32_t ) * flattenMap.size() );
  std::vector< uint8_t > history( sizeof( uint16_t ) * m_achievementData.history.size() );

  std::memcpy( unlockList.data(), m_achievementData.unlockList.data(), unlockList.size() );
  std::memcpy( progressList.data(), flattenMap.data(), progressList.size() );
  std::memcpy( history.data(), m_achievementData.history.data(), history.size() );

  db.execute( Db::CHARA_ACHIEV_UP, std::move( unlockList ), std::move( progressList ), std::move( history ), m_characterId );
}


void Player::insertDbClass( const uint8_t classJobIndex, uint8_t level ) const
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  auto& borrowAction = m_borrowActions[ classJobIndex ];

  std::vector< uint8_t > borrowActionVec( borrowAction.size() );
  db.directExecute( Db::CHARA_CLASS_INS, m_characterId, classJobIndex, 0, level, borrowActionVec );
}

void Player::updateDbSearchInfo() const
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  db.execute( Db::CHARA_SEARCHINFO_UP_SELECTCLASS, m_searchSelectClass, m_characterId );

  db.execute( Db::CHARA_SEARCHINFO_UP_SELECTREGION, m_searchSelectRegion, m_characterId );

  db.execute( Db::CHARA_SEARCHINFO_UP_SEARCHCOMMENT, std::string( m_searchMessage ), m_characterId );
}

void Player::updateDbAllQuests() const
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  for( int32_t i = 0; i < 30; i++ )
  {
    if( m_quests[ i ].getId() == 0 )
      continue;

    db.execute( Db::CHARA_QUEST_UP,
                m_quests[ i ].getSeq(),
                m_quests[ i ].getFlags(),
                m_quests[ i ].getUI8A(),
                m_quests[ i ].getUI8B(),
                m_quests[ i ].getUI8C(),
                m_quests[ i ].getUI8D(),
                m_quests[ i ].getUI8E(),
                m_quests[ i ].getUI8F(),
                // todo: do we remove this col from the db? was padding but now unused in 2.x
                0,
                m_characterId,
                m_quests[ i ].getId() );
  }
}

void Player::deleteDbQuest( uint16_t questId ) const
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  db.execute( Db::CHARA_QUEST_DEL, m_characterId, questId );
}

void Player::insertDbQuest( uint16_t questId, uint8_t index, uint8_t seq ) const
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  db.execute( Db::CHARA_QUEST_INS, m_characterId, index, questId, seq, 0, 0, 0, 0, 0, 0, 0, 0 );
}

void Player::insertDbQuest( const World::Quest& quest, uint8_t index ) const
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  db.execute( Db::CHARA_QUEST_INS,
              m_characterId,
              index,
              quest.getId(),
              quest.getSeq(),
              quest.getFlags(),
              quest.getUI8A(),
              quest.getUI8B(),
              quest.getUI8C(),
              quest.getUI8D(),
              quest.getUI8E(),
              quest.getUI8F(),
              0 );
}

ItemPtr Player::createItem( uint32_t catalogId, uint32_t quantity, bool isHq )
{
  auto& exdData = Common::Service< Data::ExdData >::ref();
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  auto& itemMgr = Common::Service< World::Manager::ItemMgr >::ref();

  auto itemInfo = exdData.getRow< Excel::Item >( catalogId );

  if( !itemInfo )
    return nullptr;

  uint8_t flags = isHq ? 1 : 0;

  ItemPtr pItem = make_Item( itemMgr.getNextUId(), catalogId, isHq );

  pItem->setStackSize( quantity );

  db.execute( "INSERT INTO charaglobalitem ( CharacterId, itemId, catalogId, stack, flags ) VALUES ( " +
               std::to_string( m_characterId ) + ", " +
               std::to_string( pItem->getUId() ) + ", " +
               std::to_string( pItem->getId() ) + ", " +
               std::to_string( quantity ) + ", " +
               std::to_string( flags ) + ");" );

  return pItem;
}

bool Player::loadInventory()
{
  auto& itemMgr = Common::Service< World::Manager::ItemMgr >::ref();
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  //////////////////////////////////////////////////////////////////////////////////////////////////////
  // load active gearset
  auto res = db.query( "SELECT storageId, container_0, container_1, container_2, container_3, "
                         "container_4, container_5, container_6, container_7, "
                         "container_8, container_9, container_10, container_11, "
                         "container_12, container_13 "
                         "FROM charaitemgearset " \
                               "WHERE CharacterId =  " + std::to_string( m_characterId ) + " " \
                               "ORDER BY storageId ASC;" );
  if( !res )
    return false;

  while( res->next() )
  {
    uint16_t storageId = res->getUInt16( 1 );

    for( uint32_t i = 1; i <= 14; i++ )
    {
      uint64_t uItemId = res->getUInt64( i + 1 );
      if( uItemId == 0 )
        continue;

      ItemPtr pItem = itemMgr.loadItem( uItemId );

      if( pItem == nullptr )
        continue;

      m_storageMap[ storageId ]->getItemMap()[ i - 1 ] = pItem;
      //equipItem( static_cast< GearSetSlot >( i - 1 ), pItem, false );
    }
  }

  res.reset();

  ///////////////////////////////////////////////////////////////////////////////////////////////////////
  // Load everything
  auto bagRes = db.query( "SELECT storageId, "
                            "container_0, container_1, container_2, container_3, container_4, "
                            "container_5, container_6, container_7, container_8, container_9, "
                            "container_10, container_11, container_12, container_13, container_14, "
                            "container_15, container_16, container_17, container_18, container_19, "
                            "container_20, container_21, container_22, container_23, container_24, "
                            "container_25, container_26, container_27, container_28, container_29, "
                            "container_30, container_31, container_32, container_33, container_34 "
                            "FROM charaiteminventory " \
                                  "WHERE CharacterId =  " + std::to_string( m_characterId ) + " " \
                                  "ORDER BY storageId ASC;" );
  if( !bagRes )
    return false;

  while( bagRes->next() )
  {
    uint16_t storageId = bagRes->getUInt16( 1 );
    for( uint32_t i = 1; i <= m_storageMap[ storageId ]->getMaxSize(); i++ )
    {
      uint64_t uItemId = bagRes->getUInt64( i + 1 );
      if( uItemId == 0 )
        continue;

      ItemPtr pItem = itemMgr.loadItem( uItemId );

      if( pItem == nullptr )
        continue;

      m_storageMap[ storageId ]->getItemMap()[ i - 1 ] = pItem;
    }
  }

  bagRes.reset();

  auto currencyRes = db.query(fmt::format("SELECT storageId, "
    "container_0, container_1, container_2, container_3, container_4, "
    "container_5, container_6, container_7, container_8, container_9, "
    "container_10, container_11 "
    "FROM charaitemcurrency " \
    "WHERE CharacterId = {0} " \
    "ORDER BY storageId ASC;", std::to_string(m_characterId)));
  if( !currencyRes )
    return false;

  while ( currencyRes->next() )
  {
    uint16_t storageId = currencyRes->getUInt16( 1 );
    for( uint32_t i = 1; i <= m_storageMap[ storageId ]->getMaxSize(); i++ )
    {
      uint32_t money = currencyRes->getUInt( i + 1 );
      auto slot = i - 1;
      auto currItem = m_storageMap[ Currency ]->getItem( slot );

      if( money == 0 )
        continue;

      if( !currItem )
      {
        currItem = createItem( currencyTypeToItem( static_cast< Common::CurrencyType >( i ) ) );
        m_storageMap[ Currency ]->setItem( slot, currItem );
      }

      m_storageMap[ Currency ]->getItem( slot )->setStackSize( money );
    }
  }

  return true;
}

bool Player::loadFriendList()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  auto res = db.query( Db::ZoneDbStatements::CHARA_FRIENDLIST_SEL, m_characterId );

  if( !res || !res->next() )
  {
    Logger::error( "Failed to load friendlist data for character#{}", m_characterId );
    return false;
  }

  auto friendList = res->getBlobVector( "CharacterIdList" );
  auto friendInviteList = res->getBlobVector( "InviteDataList" );

  if( !friendList.empty() )
    std::memcpy( m_friendList.data(), friendList.data(), friendList.size() );

  if( !friendInviteList.empty() )
    std::memcpy( m_friendInviteList.data(), friendInviteList.data(), friendInviteList.size() );

  return true;
}

bool Player::loadBlacklist()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  auto res = db.query( Db::ZoneDbStatements::CHARA_BLACKLIST_SEL, m_characterId );

  if( !res || !res->next() )
  {
    Logger::error( "Failed to load blacklist data for character#{}", m_characterId );
    return false;
  }

  auto blacklist = res->getBlobVector( "CharacterIdList" );

  if( !blacklist.empty() )
    std::memcpy( m_blacklist.data(), blacklist.data(), blacklist.size() );

  return true;
}


bool Player::syncLastDBWrite()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  auto res = db.query( "SELECT UNIX_TIMESTAMP(UPDATE_DATE) FROM charainfo WHERE characterid = " + std::to_string( m_characterId ) );

  if( !res || !res->next() )
  {
    Logger::error( "Failed to load update date for character#{}", m_characterId );
    return false;
  }

  auto lastWrite = res->getUInt64( 1 );

  m_lastDBWrite = lastWrite;

  return true;
}
