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

    // Lifecycle operations belong to the owner thread. Stop producers and
    // finish synchronous calls before closing; accepted jobs drain on close.
    bool open( const ConnectionInfo& info );
    void close();
    void keepAlive();
    std::string escapeString( std::string_view text );

    Mysql::Result query( const std::string& sql );
    std::optional< Mysql::Row > queryOne( const std::string& sql );
    // Synchronous writes return affected rows; zero is a success, errors throw.
    uint64_t execute( const std::string& sql );
    void asyncExecute( std::string sql );

    // Use only the supplied session for database work. Throw to abort; failures
    // propagate to the caller, or through future::get() for a queued job.
    void transaction( const TransactionWork& work );
    [[nodiscard]] std::future< void > asyncTransaction( TransactionWork work );

    template< typename... Args >
    Mysql::Result query( Statement index, const Args&... args )
    {
      return acquire()->query( index, { args... } );
    }

    template< typename... Args >
    std::optional< Mysql::Row > queryOne( Statement index, const Args&... args )
    {
      return acquire()->queryOne( index, { args... } );
    }

    template< typename... Args >
    uint64_t execute( Statement index, const Args&... args )
    {
      return acquire()->execute( index, { args... } );
    }

    template< typename... Args >
    void asyncExecute( Statement index, Args... args )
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
      {
        // In particular, a copied Mysql::Parameter could still point into the caller's storage.
        static_assert( std::is_arithmetic_v< Arg > || std::is_enum_v< Arg > || std::is_null_pointer_v< Arg > ||
                       std::is_same_v< Arg, std::string > || std::is_same_v< Arg, Mysql::Parameter::Bytes >,
                       "Pass values, not borrowed parameter wrappers, to asyncExecute" );
        return std::move( value );
      }
    }

    using Job = std::function< void( T& ) >;
    using Connections = Common::Util::LockedWaitQueue< std::unique_ptr< T > >;

    struct ReturnConnection
    {
      Connections& available;
      void operator()( T* connection ) const { available.push( std::unique_ptr< T >( connection ) ); }
    };
    using Lease = std::unique_ptr< T, ReturnConnection >;
    Lease acquire();
    void enqueue( Job job );

    std::unique_ptr< Connections > m_available;
    std::unique_ptr< Common::Util::LockedWaitQueue< Job > > m_jobs;
    std::vector< std::thread > m_workers;
    uint8_t m_syncCount = 0;
  };
}
