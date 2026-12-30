#pragma once

#include <Config/ConfigMgr.h>
#include <Database/DbWorkerPool.h>
#include <Database/ZoneDbConnection.h>
#include <filesystem>

#define CHECK( condition ) do { if( !( condition ) ) throw std::runtime_error( #condition ); } while( false )

inline Sapphire::Db::ConnectionInfo testDatabase( int argc, char** argv )
{
  if( argc != 2 || !std::filesystem::is_regular_file( argv[ 1 ] ) )
    throw std::runtime_error( "Pass the path to a development global.ini" );
  const std::filesystem::path path( argv[ 1 ] );
  Sapphire::Common::ConfigMgr config( path.parent_path() );
  Sapphire::Common::Config::GlobalConfig global{};
  CHECK( config.loadGlobalConfig( global, path.filename().string() ) );
  // Deterministic session reuse, including callbacks using temporary tables.
  global.database.syncThreads = global.database.asyncThreads = 1;
  return global.database;
}
