#include "SapphireApi.h"
#include <Crypt/base64.h>
#include "Session.h"
#include "PlayerMinimal.h"
#include <time.h>

#include <algorithm>
#include <sstream>
#include <stdexcept>

#include <nlohmann/json.hpp>

#include <Database/DatabaseDef.h>

using namespace Sapphire::Api;

namespace
{
  constexpr uint32_t FirstEntityId = 0x00200001;
  constexpr uint64_t FirstCharacterId = 0x0040000001000001;
}

bool SapphireApi::login( const std::string& username, const std::string& pass, std::string& sId )
{
  // check if a user with that name / password exists
  auto pQR = g_charaDb.query( Db::ZoneDbStatements::ACCOUNT_SEL_BY_NAME_PASS, username, pass );
  // found?
  if( !pQR || !pQR->next() )
    return false;

  // user found, proceed
  uint32_t accountId = pQR->getUInt( 1 );

  // session id string generation
  srand( ( uint32_t ) time( NULL ) + 42 );

  std::string sessionId;
  for( int32_t i = 0; i < 64 / 4; ++i )
  {
    short number = 0x1111 + rand() % 0xFFFF;
    char part[ 5 ];
    sprintf( part, "%04hx", number );

    if( i == 15 )
    {
      part[ 2 ] = 0;
      part[ 3 ] = 0;
    }
    sessionId += std::string( part );
  }

  // create session for the new sessionid and store to sessionlist
  auto pSession = std::make_shared< Session >();
  pSession->setAccountId( accountId );
  pSession->setSessionId( sessionId.c_str() );

  m_sessionMap[ sessionId ] = pSession;
  sId = sessionId;

  return true;
}


bool SapphireApi::insertSession( const uint32_t accountId, std::string& sId )
{
  // create session for the new sessionid and store to sessionlist
  auto pSession = std::make_shared< Session >();
  pSession->setAccountId( accountId );
  pSession->setSessionId( sId.c_str() );

  m_sessionMap[ sId ] = pSession;

  return true;
}

bool SapphireApi::createAccount( const std::string& username, const std::string& pass, std::string& sId )
{
  // get account from login name
  auto pQR = g_charaDb.query( Db::ZoneDbStatements::ACCOUNT_SEL_BY_NAME, username );
  // found?
  if( pQR && pQR->next() )
    return false;

  // we are clear and can create a new account
  // get the next free account id
  pQR = g_charaDb.query( Db::ZoneDbStatements::ACCOUNT_SEL_MAX_ID );
  if( !pQR || !pQR->next() )
    return false;
  uint32_t accountId = pQR->getUInt( 1 ) + 1;

  // store the account to the db
  g_charaDb.directExecute( Db::ZoneDbStatements::ACCOUNT_INS, accountId, username, pass,
                           static_cast< uint32_t >( time( nullptr ) ) );


  if( !login( username, pass, sId ) )
    return false;

  return true;
}

int SapphireApi::createCharacter( const uint32_t accountId, const std::string& name,
                                  const std::string& infoJson,
                                  const uint32_t gmRank )
{
  Api::PlayerMinimal newPlayer;

  newPlayer.setAccountId( accountId );
  newPlayer.setName( name.c_str() );

  auto json = nlohmann::json::parse( infoJson );

  const char* ptr = infoJson.c_str() + 50;

  std::string lookPart( ptr );
  auto pos = lookPart.find_first_of( "]" );
  if( pos != std::string::npos )
  {
    lookPart = lookPart.substr( 0, pos + 1 );
  }

  std::vector< int32_t > tmpVector;
  std::vector< int32_t > tmpVector2;

  for( auto& v : json[ "content" ] )
  {
    if( v.is_array() )
    {
      for( auto& vs : v )
      {
        tmpVector.push_back( std::stoi( std::string( vs ) ) );
      }
    }

    if( !v.empty() && !v.is_array() )
      tmpVector2.push_back( std::stoi( std::string( v ) ) );
  }

  // leaving this in for now for reference
  // BOOST_FOREACH( boost::property_tree::ptree::value_type& v, pt.get_child( "content" ) )
  //       {
  //         boost::property_tree::ptree subtree1 = v.second;
  //         BOOST_FOREACH( boost::property_tree::ptree::value_type& vs, subtree1 )
  //               {
  //                 boost::property_tree::ptree subtree2 = vs.second;
  //                 //std::cout << vs.second.data();
  //                 tmpVector.push_back( std::stoi( vs.second.data() ) );
  //               }
  //         if( !v.second.data().empty() )
  //           tmpVector2.push_back( std::stoi( v.second.data() ) );
  //       }

  std::vector< int32_t >::iterator it = tmpVector.begin();
  for( int32_t i = 0; it != tmpVector.end(); ++it, i++ )
  {
    newPlayer.setLook( i, *it );
  }

  std::string rest = infoJson.substr( pos + 53 );

  newPlayer.setVoice( tmpVector2.at( 0 ) );
  newPlayer.setGuardianDeity( tmpVector2.at( 1 ) );
  newPlayer.setBirthDay( tmpVector2.at( 3 ), tmpVector2.at( 2 ) );
  newPlayer.setClass( tmpVector2.at( 4 ) );
  newPlayer.setTribe( tmpVector2.at( 5 ) );
  newPlayer.setGmRank( gmRank );

  g_charaDb.transaction( [&]( Db::Transaction& tx )
  {
    // Lock the high end of the character primary key before choosing the next IDs.
    auto last = tx.query( "SELECT CharacterId FROM charainfo ORDER BY CharacterId DESC LIMIT 1 FOR UPDATE" );
    newPlayer.setCharacterId( last->next() ? std::max( FirstCharacterId, last->getUInt64( 1 ) + 1 ) : FirstCharacterId );

    auto entity = tx.query( "SELECT COALESCE(MAX(EntityId), 0) FROM charainfo" );
    if( !entity->next() )
      throw std::runtime_error( "Failed to allocate character entity ID" );
    newPlayer.setId( std::max( FirstEntityId, entity->getUInt( 1 ) + 1 ) );

    newPlayer.saveAsNew( tx );
  } );

  return newPlayer.getAccountId();
}

void SapphireApi::deleteCharacter( std::string name, const uint32_t accountId )
{
  PlayerMinimal deletePlayer;
  auto charList = getCharList( accountId );
  for( uint32_t i = 0; i < charList.size(); i++ )
  {
    PlayerMinimal tmpPlayer = charList.at( i );

    if( tmpPlayer.getName() == name )
    {
      deletePlayer = tmpPlayer;
      break;
    }
  }

  auto id = deletePlayer.getCharacterId();

  g_charaDb.execute( "DELETE FROM charainfo WHERE CharacterId = " + std::to_string( id ) + ";" );
  g_charaDb.execute( "DELETE FROM characlass WHERE CharacterId = " + std::to_string( id ) + ";" );
  g_charaDb.execute( "DELETE FROM charaglobalitem WHERE CharacterId = " + std::to_string( id ) + ";" );
  g_charaDb.execute( "DELETE FROM charainfoblacklist WHERE CharacterId = " + std::to_string( id ) + ";" );
  g_charaDb.execute( "DELETE FROM charainfofriendlist WHERE CharacterId = " + std::to_string( id ) + ";" );
  g_charaDb.execute( "DELETE FROM charainfolinkshell WHERE CharacterId = " + std::to_string( id ) + ";" );
  g_charaDb.execute( "DELETE FROM charainfosearch WHERE CharacterId = " + std::to_string( id ) + ";" );
  g_charaDb.execute( "DELETE FROM charaitemcrystal WHERE CharacterId = " + std::to_string( id ) + ";" );
  g_charaDb.execute( "DELETE FROM charaiteminventory WHERE CharacterId = " + std::to_string( id ) + ";" );
  g_charaDb.execute( "DELETE FROM charaitemgearset WHERE CharacterId = " + std::to_string( id ) + ";" );
  g_charaDb.execute( "DELETE FROM charaquest WHERE CharacterId = " + std::to_string( id ) + ";" );
  g_charaDb.execute( "DELETE FROM charainfoachievement WHERE CharacterId = " + std::to_string( id ) + ";" );
  g_charaDb.execute( "DELETE FROM charaitemcurrency WHERE CharacterId = " + std::to_string( id ) + ";" );
  g_charaDb.execute( "DELETE FROM charamonsternote WHERE CharacterId = " + std::to_string( id ) + ";" );
}

std::vector< PlayerMinimal > SapphireApi::getCharList( uint32_t accountId )
{

  std::vector< Api::PlayerMinimal > charList;

  auto pQR = g_charaDb.query( Db::ZoneDbStatements::CHARA_SEL_BY_ACCOUNT_ID, accountId );
  if( !pQR )
    return charList;

  while( pQR->next() )
  {
    Api::PlayerMinimal player;

    auto charId = pQR->getUInt64( 1 );

    player.load( charId );

    charList.push_back( player );
  }
  return charList;
}

bool SapphireApi::checkNameTaken( std::string_view name )
{
  auto pQR = g_charaDb.query( Db::ZoneDbStatements::CHARA_SEL_BY_NAME, std::string( name ) );

  if( !pQR || !pQR->next() )
    return false;
  else
    return true;
}

uint32_t SapphireApi::getNextEntityId()
{
  auto result = g_charaDb.query( "SELECT MAX(EntityId) FROM charainfo" );
  return result && result->next() ? std::max( FirstEntityId, result->getUInt( 1 ) + 1 ) : FirstEntityId;
}

uint64_t SapphireApi::getNextCharaId()
{
  auto result = g_charaDb.query( "SELECT MAX(CharacterId) FROM charainfo" );
  return result && result->next() ? std::max( FirstCharacterId, result->getUInt64( 1 ) + 1 ) : FirstCharacterId;
}

int SapphireApi::checkSession( const std::string& sId )
{
  auto it = m_sessionMap.find( sId );

  if( it == m_sessionMap.end() )
    return -1;

  return it->second->getAccountId();
}


bool SapphireApi::removeSession( const std::string& sId )
{
  auto it = m_sessionMap.find( sId );

  if( it != m_sessionMap.end() )
    m_sessionMap.erase( sId );

  return true;
}
