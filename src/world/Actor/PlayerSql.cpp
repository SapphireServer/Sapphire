#include <algorithm>
#include <set>

#include <Common.h>
#include <Logging/Logger.h>
#include <Exd/ExdData.h>
#include <Database/CharacterFlags.h>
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
  auto row = db.queryOne( Db::ZoneDbStatements::CHARA_SEL, characterId );

  if( !row )
    return false;

  m_id = row->get< uint32_t >( "EntityId" );

  auto name = row->text( "Name" );
  std::memset( m_name, 0, sizeof( m_name ) );
  std::copy_n( name.data(), std::min( name.size(), sizeof( m_name ) - 1 ), m_name );

  auto zoneId = row->get< uint32_t >( "TerritoryType" );
  m_territoryId = row->get< uint32_t >( "TerritoryId" );
  m_prevTerritoryTypeId = row->get< uint32_t >( "OTerritoryType" );
  m_prevTerritoryId = row->get< uint32_t >( "OTerritoryId" );

  // Position
  m_pos.x = row->get< float >( "PosX" );
  m_pos.y = row->get< float >( "PosY" );
  m_pos.z = row->get< float >( "PosZ" );
  setRot( row->get< float >( "PosR" ) );

  m_prevPos.x = row->get< float >( "OPosX" );
  m_prevPos.y = row->get< float >( "OPosY" );
  m_prevPos.z = row->get< float >( "OPosZ" );
  m_prevRot = row->get< float >( "OPosR" );

  m_territoryTypeId = zoneId;

  // Model
  row->readBlob( "Customize", m_customize );

  m_modelMainWeapon = row->get< uint64_t >( "ModelMainWeapon" );

  row->readBlob( "ModelEquip", m_modelEquip );

  // Minimal info

  m_guardianDeity = row->get< uint8_t >( "GuardianDeity" );
  m_birthDay = row->get< uint8_t >( "BirthDay" );
  m_birthMonth = row->get< uint8_t >( "BirthMonth" );
  m_status = static_cast< ActorStatus >( row->get< uint32_t >( "Status" ) );
  m_emoteMode = row->get< uint32_t >( "EmoteModeType" );

  m_activeTitle = row->get< uint16_t >( "ActiveTitle" );

  m_class = static_cast< ClassJob >( row->get< uint32_t >( "Class" ) );
  m_homePoint = row->get< uint8_t >( "Homepoint" );
  m_firstClass = static_cast< ClassJob >( row->get< uint32_t >( "FirstClass" ) );

  // Additional data
  m_voice = row->get< uint8_t >( "Voice" );
  m_startTown = row->get< uint8_t >( "StartTown" );
  m_playTime = row->get< uint32_t >( "TotalPlayTime" );

  m_bNewGame = row->get< bool >( "IsNewGame" );
  m_bNewAdventurer = row->get< bool >( "IsNewAdventurer" );
  m_openingSequence = row->get< uint8_t >( "OpeningSequence" );

  // check if opening sequence should be skipped
  auto& server = Common::Service< World::WorldServer >::ref();
  auto skipOpening = server.getConfig().skipOpening;
  if( m_openingSequence < 2 && skipOpening )
    m_openingSequence = 2;

  m_gc = row->get< uint8_t >( "GrandCompany" );
  m_cfPenaltyUntil = row->get< uint32_t >( "CFPenaltyUntil" );
  m_activeTitle = row->get< uint16_t >( "ActiveTitle" );

  m_gmRank = row->get< uint8_t >( "GMRank" );

  m_equippedMannequin = row->get< uint8_t >( "EquippedMannequin" );

  m_configFlags = row->get< uint8_t >( "EquipDisplayFlags" );

  m_pose = row->get< uint8_t >( "Pose" );

  // Blobs

  Db::readCharacterFlags( *row, "HowTo", m_howTo, 33 );
  Db::readCharacterFlags( *row, "QuestCompleteFlags", m_questCompleteFlags, 476 );
  Db::readCharacterFlags( *row, "Aetheryte", m_aetheryte, 17 );
  Db::readCharacterFlags( *row, "Discovery", m_discovery, 421 );
  Db::readCharacterFlags( *row, "Minions", m_minionGuide, 40 );
  Db::readCharacterFlags( *row, "Mounts", m_mountGuide, 17 );
  row->readBlob( "QuestTracking", m_questTracking );
  row->readBlob( "Unlocks", m_unlocks );
  row->readBlob( "TitleList", m_titleList );
  row->readBlob( "Orchestrion", m_orchestrion );
  row->readBlob( "GrandCompanyRank", m_gcRank );

  // Stats
  m_hp = row->get< uint32_t >( "Hp" );
  m_mp = row->get< uint32_t >( "Mp" );
  m_tp = row->get< uint32_t >( "Tp" );
  m_mount = row->get< uint8_t >( "Mount" );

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
  for( size_t idx = 0; idx < 30; ++ idx )
    m_quests[ idx ] = World::Quest();

  for( auto row : db.query( Db::ZoneDbStatements::CHARA_SEL_QUEST, m_characterId ) )
  {
    auto slotId = row.get< uint8_t >( 2 );
    if( slotId >= m_quests.size() )
      continue;

    auto quest = World::Quest( row.get< uint16_t >( 3 ), row.get< uint8_t >( 4 ), row.get< uint8_t >( 5 ) );
    quest.setUI8A( row.get< uint8_t >( 6 ) );
    quest.setUI8B( row.get< uint8_t >( 7 ) );
    quest.setUI8C( row.get< uint8_t >( 8 ) );
    quest.setUI8D( row.get< uint8_t >( 9 ) );
    quest.setUI8E( row.get< uint8_t >( 10 ) );
    quest.setUI8F( row.get< uint8_t >( 11 ) );
    m_quests[ slotId ] = quest;
  }

  return true;

}

bool Player::loadAchievements()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  for( auto row : db.query( Db::ZoneDbStatements::CHARA_ACHIEV_SEL, m_characterId ) )
  {
    // progress data is a packed list of ( key, value ) uint32 pairs
    auto progressData = row.blob( "ProgressData" );
    std::unordered_map< uint32_t, uint32_t > progressMap;
    for( size_t offset = 0; offset + 2 * sizeof( uint32_t ) <= progressData.size(); offset += 2 * sizeof( uint32_t ) )
    {
      uint32_t key, val;
      std::memcpy( &key, progressData.data() + offset, sizeof( key ) );
      std::memcpy( &val, progressData.data() + offset + sizeof( key ), sizeof( val ) );
      progressMap[ key ] = val;
    }

    row.readBlob( "UnlockList", m_achievementData.unlockList );
    m_achievementData.progressData = std::move( progressMap );

    // characters created by older versions were given a 20 byte all-zero history blob
    // while the history is 10 bytes; an empty history in either form is valid
    constexpr size_t legacyHistorySize = 20;
    auto history = row.blob( "HistoryList" );
    if( history.size() == legacyHistorySize && std::all_of( history.begin(), history.end(), []( uint8_t b ) { return b == 0; } ) )
      m_achievementData.history.fill( 0 );
    else
      row.readBlob( "HistoryList", m_achievementData.history );
  }

  return true;
}

bool Player::loadClassData()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  // ClassIdx, Exp, Lvl, BorrowAction
  for( auto row : db.query( Db::ZoneDbStatements::CHARA_CLASS_SEL, m_characterId ) )
  {
    auto index = row.get< uint16_t >( 1 );
    if( index >= m_classArray.size() || index >= m_expArray.size() || index >= m_borrowActions.size() )
      continue;

    m_classArray[ index ] = row.get< uint8_t >( 3 );
    m_expArray[ index ] = row.get< uint32_t >( 2 );
    row.readBlob( "BorrowAction", m_borrowActions[ index ] );
  }

  return true;
}

bool Player::loadSearchInfo()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  auto row = db.queryOne( Db::ZoneDbStatements::CHARA_SEL_SEARCHINFO, m_characterId );

  if( !row )
  {
    Logger::error( "Failed to load search info for character#{}", m_characterId );
    return false;
  }

  m_searchSelectClass = row->get< uint8_t >( 2 );
  m_searchSelectRegion = row->get< uint8_t >( 3 );

  // todo: internally use an std::string instead of a char[]
  auto searchMessage = row->text( 4 );
  std::memset( m_searchMessage, 0, sizeof( m_searchMessage ) );
  std::copy_n( searchMessage.data(), std::min( searchMessage.size(), sizeof( m_searchMessage ) - 1 ), m_searchMessage );

  return true;
}


bool Player::loadHuntingLog()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  auto row = db.queryOne( Db::ZoneDbStatements::CHARA_MONSTERNOTE_SEL, m_characterId );

  if( !row )
  {
    Logger::error( "Failed to load hunting log data for character#{}", m_characterId );
    return false;
  }

  // each category is the rank byte followed by the entries
  for( auto i = 0; i < 12; ++i )
  {
    auto cat = row->blob( fmt::format( "Category_{}", i ) );
    auto& entry = m_huntingLogEntries[ i ];
    static_assert( sizeof( entry ) == 41 );
    if( cat.size() > sizeof( entry ) )
      throw Mysql::Error( "Oversized hunting log category" );
    entry = {};
    std::memcpy( &entry, cat.data(), cat.size() );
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

  db.asyncExecute( Db::CHARA_UP,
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
              m_characterId ); // 56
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

  db.asyncExecute( Db::CHARA_CLASS_UP,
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

  db.asyncExecute( Db::CHARA_MONSTERNOTE_UP,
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

  db.asyncExecute( Db::CHARA_FRIENDLIST_UP, std::move( friendIds ), std::move( inviteIds ), m_characterId );
}


void Player::updateDbBlacklist()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();

  std::vector< uint8_t > blIds( 1600 );

  std::memcpy( blIds.data(), m_blacklist.data(), 1600 );

  db.asyncExecute( Db::CHARA_BLACKLIST_UP, std::move( blIds ), m_characterId );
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

  db.asyncExecute( Db::CHARA_ACHIEV_UP, std::move( unlockList ), std::move( progressList ), std::move( history ), m_characterId );
}


void Player::insertDbClass( const uint8_t classJobIndex, uint8_t level ) const
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  auto& borrowAction = m_borrowActions[ classJobIndex ];

  std::vector< uint8_t > borrowActionVec( borrowAction.size() );
  db.execute( Db::CHARA_CLASS_INS, m_characterId, classJobIndex, 0, level, borrowActionVec );
}

void Player::updateDbSearchInfo() const
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  db.asyncExecute( Db::CHARA_SEARCHINFO_UP_SELECTCLASS, m_searchSelectClass, m_characterId );

  db.asyncExecute( Db::CHARA_SEARCHINFO_UP_SELECTREGION, m_searchSelectRegion, m_characterId );

  db.asyncExecute( Db::CHARA_SEARCHINFO_UP_SEARCHCOMMENT, std::string( m_searchMessage ), m_characterId );
}

void Player::updateDbAllQuests() const
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  for( int32_t i = 0; i < 30; i++ )
  {
    if( m_quests[ i ].getId() == 0 )
      continue;

    db.asyncExecute( Db::CHARA_QUEST_UP,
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
  db.asyncExecute( Db::CHARA_QUEST_DEL, m_characterId, questId );
}

void Player::insertDbQuest( uint16_t questId, uint8_t index, uint8_t seq ) const
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  db.asyncExecute( Db::CHARA_QUEST_INS, m_characterId, index, questId, seq, 0, 0, 0, 0, 0, 0, 0, 0 );
}

void Player::insertDbQuest( const World::Quest& quest, uint8_t index ) const
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  db.asyncExecute( Db::CHARA_QUEST_INS,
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

  db.asyncExecute( "INSERT INTO charaglobalitem ( CharacterId, itemId, catalogId, stack, flags ) VALUES ( " +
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
  for( auto row : db.query( "SELECT storageId, container_0, container_1, container_2, container_3, "
                              "container_4, container_5, container_6, container_7, "
                              "container_8, container_9, container_10, container_11, "
                              "container_12, container_13 "
                              "FROM charaitemgearset " \
                                    "WHERE CharacterId =  " + std::to_string( m_characterId ) + " " \
                                    "ORDER BY storageId ASC;" ) )
  {
    uint16_t storageId = row.get< uint16_t >( 1 );

    for( uint32_t i = 1; i <= 14; i++ )
    {
      uint64_t uItemId = row.get< uint64_t >( i + 1 );
      if( uItemId == 0 )
        continue;

      ItemPtr pItem = itemMgr.loadItem( uItemId );

      if( pItem == nullptr )
        continue;

      m_storageMap[ storageId ]->getItemMap()[ i - 1 ] = pItem;
      //equipItem( static_cast< GearSetSlot >( i - 1 ), pItem, false );
    }
  }

  ///////////////////////////////////////////////////////////////////////////////////////////////////////
  // Load everything
  for( auto row : db.query( "SELECT storageId, "
                              "container_0, container_1, container_2, container_3, container_4, "
                              "container_5, container_6, container_7, container_8, container_9, "
                              "container_10, container_11, container_12, container_13, container_14, "
                              "container_15, container_16, container_17, container_18, container_19, "
                              "container_20, container_21, container_22, container_23, container_24, "
                              "container_25, container_26, container_27, container_28, container_29, "
                              "container_30, container_31, container_32, container_33, container_34 "
                              "FROM charaiteminventory " \
                                    "WHERE CharacterId =  " + std::to_string( m_characterId ) + " " \
                                    "ORDER BY storageId ASC;" ) )
  {
    uint16_t storageId = row.get< uint16_t >( 1 );
    for( uint32_t i = 1; i <= m_storageMap[ storageId ]->getMaxSize(); i++ )
    {
      uint64_t uItemId = row.get< uint64_t >( i + 1 );
      if( uItemId == 0 )
        continue;

      ItemPtr pItem = itemMgr.loadItem( uItemId );

      if( pItem == nullptr )
        continue;

      m_storageMap[ storageId ]->getItemMap()[ i - 1 ] = pItem;
    }
  }

  for( auto row : db.query( fmt::format( "SELECT storageId, "
    "container_0, container_1, container_2, container_3, container_4, "
    "container_5, container_6, container_7, container_8, container_9, "
    "container_10, container_11 "
    "FROM charaitemcurrency " \
    "WHERE CharacterId = {0} " \
    "ORDER BY storageId ASC;", std::to_string( m_characterId ) ) ) )
  {
    uint16_t storageId = row.get< uint16_t >( 1 );
    for( uint32_t i = 1; i <= m_storageMap[ storageId ]->getMaxSize(); i++ )
    {
      uint32_t money = row.get< uint32_t >( i + 1 );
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
  auto row = db.queryOne( Db::ZoneDbStatements::CHARA_FRIENDLIST_SEL, m_characterId );

  if( !row )
  {
    Logger::error( "Failed to load friendlist data for character#{}", m_characterId );
    return false;
  }

  row->readBlob( "CharacterIdList", m_friendList );
  row->readBlob( "InviteDataList", m_friendInviteList );

  return true;
}

bool Player::loadBlacklist()
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  auto row = db.queryOne( Db::ZoneDbStatements::CHARA_BLACKLIST_SEL, m_characterId );

  if( !row )
  {
    Logger::error( "Failed to load blacklist data for character#{}", m_characterId );
    return false;
  }

  row->readBlob( "CharacterIdList", m_blacklist );

  return true;
}


bool Player::syncLastDBWrite() try
{
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  auto row = db.queryOne( "SELECT UNIX_TIMESTAMP(UPDATE_DATE) FROM charainfo WHERE characterid = " + std::to_string( m_characterId ) );

  if( !row )
  {
    Logger::error( "Failed to load update date for character#{}", m_characterId );
    return false;
  }

  m_lastDBWrite = row->get< uint64_t >( 1 );

  return true;
}
catch( const Mysql::Error& error )
{
  Logger::error( "Failed to read last write for character {}: {}", m_characterId, error.what() );
  return false;
}
