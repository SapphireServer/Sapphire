#pragma once

#include "DbConnection.h"
#include "Util/LockedWaitQueue.h"
#include <functional>
#include <future>
#include <thread>
#include <tuple>

namespace Sapphire::Db
{
  template< class T >
  class DbWorkerPool
  {
  public:
    using Statement = typename T::Statements;

    ~DbWorkerPool();
    bool open( const ConnectionInfo& info );
    void close();
    void keepAlive();
    std::string escapeString( std::string_view text );

    std::shared_ptr< Mysql::ResultSet > query( const std::string& sql, bool streaming = false );
    bool directExecute( const std::string& sql );
    void execute( std::string sql );

    // Use only the supplied session for database work. Throw to abort; failures
    // propagate to the caller, or through future::get() for a queued job.
    void transaction( const TransactionWork& work );
    [[nodiscard]] std::future< void > asyncTransaction( TransactionWork work );

    template< typename... Args >
    std::shared_ptr< Mysql::PreparedResultSet > query( Statement index, const Args&... args )
    {
      auto connection = acquire();
      auto result = connection->query( index, { args... } );
      // The cursor still reads from the cached native statement until destruction.
      if( result )
        result->setLifetimeGuard( std::shared_ptr< void >( std::move( connection ) ) );
      return result;
    }

    template< typename... Args >
    bool directExecute( Statement index, const Args&... args )
    {
      return acquire()->execute( index, { args... } );
    }

    template< typename... Args >
    void execute( Statement index, Args... args )
    {
      // The queue owns every argument. Bind only on the worker that runs the command.
      enqueue( [index, values = std::make_tuple( own( std::move( args ) )... )]( T& connection )
      {
        std::apply( [&]( const auto&... inputs ) { connection.execute( index, { inputs... } ); }, values );
      } );
    }

  private:
    template< typename Arg >
    static auto own( Arg&& value )
    {
      if constexpr( std::is_same_v< Arg, std::string_view > || std::is_same_v< Arg, const char* > || std::is_same_v< Arg, char* > )
        return std::string( value );
      else
        return std::move( value );
    }

    using Job = std::function< void( T& ) >;
    using Connections = Common::Util::LockedWaitQueue< std::unique_ptr< T > >;

    // Outstanding results can outlive the pool, including across close/open.
    struct ReturnConnection
    {
      std::weak_ptr< Connections > available;
      void operator()( T* connection ) const
      {
        std::unique_ptr< T > owner( connection );
        if( auto queue = available.lock() )
          queue->push( std::move( owner ) );
      }
    };
    using Lease = std::unique_ptr< T, ReturnConnection >;
    Lease acquire();
    void enqueue( Job job );

    std::shared_ptr< Connections > m_available;
    std::unique_ptr< Common::Util::LockedWaitQueue< Job > > m_jobs;
    std::vector< std::thread > m_workers;
    uint8_t m_syncCount = 0;
  };
}
