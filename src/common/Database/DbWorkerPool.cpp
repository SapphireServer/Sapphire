#include "DbWorkerPool.h"
#include "ZoneDbConnection.h"
#include "Logging/Logger.h"
#include <stdexcept>

namespace Sapphire::Db
{
  template< class T >
  DbWorkerPool< T >::~DbWorkerPool()
  {
    close();
  }

  template< class T >
  bool DbWorkerPool< T >::open( const ConnectionInfo& info )
  {
    if( !info.syncThreads || !info.asyncThreads || info.asyncThreads > 32 )
    {
      Logger::error( "[DbPool] Set SyncThreads to at least 1 and AsyncThreads to 1-32" );
      return false;
    }

    close();
    auto available = std::make_unique< Connections >();
    for( size_t i = 0; i < info.syncThreads; ++i )
    {
      auto connection = std::make_unique< T >( info, CONNECTION_SYNC );
      if( !connection->open() )
        return false;
      available->push( std::move( connection ) );
    }

    m_jobs = std::make_unique< Common::Util::LockedWaitQueue< Job > >();
    m_workers.reserve( info.asyncThreads );
    for( size_t i = 0; i < info.asyncThreads; ++i )
    {
      auto connection = std::make_unique< T >( info, CONNECTION_ASYNC );
      if( !connection->open() )
      {
        close();
        return false;
      }
      m_workers.emplace_back( [jobs = m_jobs.get(), db = std::move( connection )]
      {
        while( auto job = jobs->waitAndPop() )
        {
          try
          {
            job( *db );
          }
          catch( const Mysql::Error& error )
          {
            Logger::error( "[DbPool] Asynchronous command failed: {}", error.what() );
          }
        }
      } );
    }
    m_available = std::move( available );
    m_syncCount = info.syncThreads;
    Logger::info( "[DbPool] Opened {} with {} sync and {} async connections", info.database, info.syncThreads, info.asyncThreads );
    return true;
  }

  template< class T >
  void DbWorkerPool< T >::close()
  {
    if( m_jobs )
    {
      m_jobs->close();
      for( auto& worker : m_workers )
        worker.join();
      m_workers.clear();
      m_jobs.reset();
    }
    if( m_available )
    {
      m_available->close();
      m_available.reset();
      m_syncCount = 0;
    }
  }

  template< class T >
  typename DbWorkerPool< T >::Lease DbWorkerPool< T >::acquire()
  {
    if( !m_available )
      throw Mysql::Error( "Database pool is not open" );
    auto connection = m_available->waitAndPop();
    return Lease( connection.release(), ReturnConnection{ *m_available } );
  }

  template< class T >
  void DbWorkerPool< T >::enqueue( Job job )
  {
    if( !m_jobs )
      throw Mysql::Error( "Database pool is not open" );
    m_jobs->push( std::move( job ) );
  }

  template< class T >
  void DbWorkerPool< T >::keepAlive()
  {
    for( size_t i = 0; i < m_syncCount; ++i )
    {
      auto connection = m_available->tryPop();
      if( !connection )
        break;
      connection->ping();
      m_available->push( std::move( connection ) );
    }
    for( size_t i = 0; i < m_workers.size(); ++i )
      enqueue( []( T& db ) { db.ping(); } );
  }

  template< class T >
  std::string DbWorkerPool< T >::escapeString( std::string_view text )
  {
    return acquire()->escapeString( text );
  }

  template< class T >
  Mysql::Result DbWorkerPool< T >::query( const std::string& sql )
  {
    return acquire()->query( sql );
  }

  template< class T >
  std::optional< Mysql::Row > DbWorkerPool< T >::queryOne( const std::string& sql )
  {
    return acquire()->queryOne( sql );
  }

  template< class T >
  uint64_t DbWorkerPool< T >::execute( const std::string& sql )
  {
    return acquire()->execute( sql );
  }

  template< class T >
  void DbWorkerPool< T >::asyncExecute( std::string sql )
  {
    enqueue( [sql = std::move( sql )]( T& db ) { db.execute( sql ); } );
  }

  template< class T >
  void DbWorkerPool< T >::transaction( const TransactionWork& work )
  {
    acquire()->transaction( work );
  }

  template< class T >
  std::future< void > DbWorkerPool< T >::asyncTransaction( TransactionWork work )
  {
    auto task = std::make_shared< std::packaged_task< void( T& ) > >(
      [work = std::move( work )]( T& db ) { db.transaction( work ); } );
    auto result = task->get_future();
    enqueue( [task = std::move( task )]( T& db ) { ( *task )( db ); } );
    return result;
  }

  template class DbWorkerPool< ZoneDbConnection >;
}
