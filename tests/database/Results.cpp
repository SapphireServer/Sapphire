#include "TestDatabase.h"
#include <Common.h>
#include <Database/CharacterFlags.h>
#include <algorithm>
#include <iostream>

using namespace Sapphire;

static void checkNativeResults( const Db::ConnectionInfo& info )
{
  const std::string text( "A\0B", 3 );
  std::vector< uint8_t > bytes( 300000, 0xab );
  bytes.front() = 0;
  bytes.back() = 0xff;

  auto first = [&]
  {
    Mysql::Connection connection( info.host, info.user, info.password, {}, info.port );
    auto stmt = connection.prepareStatement(
      "SELECT CAST(? AS UNSIGNED) AS Id, ? AS Name, ? AS Payload, NULL AS Missing, '' AS Empty" );
    auto row = stmt->queryOne( { UINT64_MAX, text, bytes } );
    auto next = stmt->queryOne( { 1, "other", std::vector< uint8_t >{} } );
    CHECK( next && next->get< uint64_t >( 1 ) == 1 && next->blob( 3 ).empty() );
    return row;
  }();

  CHECK( first && first->get< uint64_t >( "ID" ) == UINT64_MAX );
  CHECK( first->text( 2 ) == text );
  auto payload = first->blob( "Payload" );
  CHECK( std::equal( bytes.begin(), bytes.end(), payload.begin(), payload.end() ) );
  CHECK( first->isNull( 4 ) && !first->isNull( 5 ) && first->text( 5 ).empty() );

  std::array< uint8_t, 4 > fixed{ 1, 2, 3, 4 };
  first->readBlob( 2, fixed );
  CHECK( fixed[ 0 ] == 'A' && fixed[ 1 ] == 0 && fixed[ 2 ] == 'B' && fixed[ 3 ] == 0 );
  const auto original = fixed;
  bool rejected = false;
  try { first->readBlob( 3, fixed ); }
  catch( const Mysql::Error& ) { rejected = true; }
  CHECK( rejected && fixed == original );
}

template< size_t N >
static void checkLegacyFlags( const Mysql::RowView& row, std::string_view column, size_t width )
{
  std::array< uint8_t, N > flags{};
  flags.fill( 0xff );
  CHECK( row.blob( column ).size() == width );
  Db::readCharacterFlags( row, column, flags, width );
  CHECK( flags.front() == 0x81 && std::all_of( flags.begin() + 1, flags.end(), []( uint8_t b ) { return b == 0; } ) );
}

static void checkCharacterData( Db::DbWorkerPool< Db::ZoneDbConnection >& db )
{
  auto row = db.queryOne( "SELECT CAST(X'81' AS BINARY(33)) AS HowTo, CAST(X'81' AS BINARY(17)) AS Aetheryte, "
                          "CAST(X'81' AS BINARY(40)) AS Minions, CAST(X'81' AS BINARY(17)) AS Mounts, "
                          "CAST(X'81' AS BINARY(421)) AS Discovery, CAST(X'81' AS BINARY(476)) AS QuestCompleteFlags, "
                          "CONCAT(REPEAT(X'00', 16), X'01') AS NonzeroTail, CAST(X'81' AS BINARY(18)) AS UnknownWidth" );
  CHECK( row );
  checkLegacyFlags< Common::ARRSIZE_HOWTO >( *row, "HowTo", 33 );
  checkLegacyFlags< Common::ARRSIZE_AETHERYTES >( *row, "Aetheryte", 17 );
  checkLegacyFlags< Common::ARRSIZE_MINIONS >( *row, "Minions", 40 );
  checkLegacyFlags< Common::ARRSIZE_MOUNTS >( *row, "Mounts", 17 );
  checkLegacyFlags< Common::ARRSIZE_DISCOVERY >( *row, "Discovery", 421 );
  checkLegacyFlags< Common::ARRSIZE_QUESTCOMPLETE >( *row, "QuestCompleteFlags", 476 );

  for( const auto* column : { "NonzeroTail", "UnknownWidth" } )
  {
    std::array< uint8_t, Common::ARRSIZE_MOUNTS > flags{};
    flags.fill( 0x55 );
    const auto original = flags;
    bool rejected = false;
    try { Db::readCharacterFlags( *row, column, flags, 17 ); }
    catch( const Mysql::Error& ) { rejected = true; }
    CHECK( rejected && flags == original );
  }
}

static void checkPool( const Db::ConnectionInfo& info )
{
  Db::DbWorkerPool< Db::ZoneDbConnection > db;
  CHECK( db.open( info ) );
  checkCharacterData( db );
  CHECK( !db.queryOne( "SELECT 1 WHERE FALSE" ) );
  CHECK( db.query( "SELECT 1 WHERE FALSE" ).empty() );
  bool failed = false;
  try { db.queryOne( "SELECT FROM" ); }
  catch( const Mysql::Error& error ) { failed = error.code() != 0; }
  CHECK( failed );

  failed = false;
  try { db.queryOne( Db::ACCOUNT_SEL_BY_NAME_PASS, "never-log-this" ); }
  catch( const Mysql::Error& error )
  {
    const std::string message = error.what();
    failed = message.find( "(sync)" ) != std::string::npos &&
             message.find( "Statement " + std::to_string( Db::ACCOUNT_SEL_BY_NAME_PASS ) ) != std::string::npos &&
             message.find( "never-log-this" ) == std::string::npos;
  }
  CHECK( failed );

  // An early return must drain remaining rows, even when reusing the only session.
  auto one = db.queryOne( "SELECT 1 UNION ALL SELECT 2" );
  CHECK( one && one->get< int >( 1 ) == 1 );
  auto rows = db.query( Db::ACCOUNT_SEL_MAX_ID );
  CHECK( rows.size() == 1 );
  for( auto row : rows )
  {
    const auto id = row.get< uint64_t >( 1 );
    auto nested = db.queryOne( Db::ACCOUNT_SEL_MAX_ID );
    CHECK( nested && row.get< uint64_t >( 1 ) == id );
  }
  auto raw = db.query( "SELECT 11 UNION ALL SELECT 12" );
  db.close();
  int sum = 0;
  for( auto row : raw )
    sum += row.get< int >( 1 );
  CHECK( sum == 23 && one->get< int >( 1 ) == 1 );
}

int main( int argc, char** argv ) try
{
  const auto info = testDatabase( argc, argv );
  checkNativeResults( info );
  checkPool( info );
  std::cout << "Database result checks passed\n";
  return 0;
}
catch( const std::exception& error )
{
  std::cerr << error.what() << '\n';
  return 1;
}
