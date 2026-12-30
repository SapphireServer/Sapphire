#include <Config/ConfigMgr.h>
#include <Database/DbWorkerPool.h>
#include <Database/ZoneDbConnection.h>
#include <algorithm>
#include <iostream>

using namespace Sapphire;

#define CHECK( condition ) do { if( !( condition ) ) throw std::runtime_error( #condition ); } while( false )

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

static void checkPool( Db::ConnectionInfo info )
{
  info.syncThreads = info.asyncThreads = 1;
  Db::DbWorkerPool< Db::ZoneDbConnection > db;
  CHECK( db.open( info ) );
  CHECK( !db.queryOne( "SELECT 1 WHERE FALSE" ) );
  CHECK( db.query( "SELECT 1 WHERE FALSE" ).empty() );
  bool failed = false;
  try { db.queryOne( "SELECT FROM" ); }
  catch( const Mysql::Error& error ) { failed = error.code() != 0; }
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
  if( argc != 2 || !std::filesystem::is_regular_file( argv[ 1 ] ) )
    throw std::runtime_error( "Usage: database_results_test <path to global.ini>" );
  const std::filesystem::path path( argv[ 1 ] );
  Common::ConfigMgr config( path.parent_path() );
  Common::Config::GlobalConfig global{};
  CHECK( config.loadGlobalConfig( global, path.filename().string() ) );
  checkNativeResults( global.database );
  checkPool( global.database );
  std::cout << "Database result checks passed\n";
  return 0;
}
catch( const std::exception& error )
{
  std::cerr << error.what() << '\n';
  return 1;
}
