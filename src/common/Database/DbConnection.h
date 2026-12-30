#pragma once

#include "DbCommon.h"
#include <MySqlConnection.h>
#include <chrono>
#include <functional>
#include <optional>
#include <type_traits>
#include <utility>

namespace Sapphire::Db
{
  enum ConnectionFlags
  {
    CONNECTION_ASYNC = 0x1,
    CONNECTION_SYNC = 0x2,
    CONNECTION_BOTH = CONNECTION_ASYNC | CONNECTION_SYNC
  };

  class Transaction;

  // std::function<void(...)> alone would silently discard a callback's `return false`
  // and commit. Require an actual void callback; throwing is the only abort path.
  class TransactionWork
  {
  public:
    template< typename F, std::enable_if_t< std::is_void_v< std::invoke_result_t< F&, Transaction& > >, int > = 0 >
    TransactionWork( F&& callback ) : m_callback( std::forward< F >( callback ) ) {}

  private:
    friend class DbConnection;
    std::function< void( Transaction& ) > m_callback;
  };

  // Used by one worker or one synchronous lease at a time.
  class DbConnection
  {
  public:
    explicit DbConnection( const ConnectionInfo& info, ConnectionFlags flags = CONNECTION_SYNC );
    virtual ~DbConnection() = default;
    DbConnection( const DbConnection& ) = delete;
    DbConnection& operator=( const DbConnection& ) = delete;

    bool open();
    void close();
    bool ping();
    void transaction( const TransactionWork& work );
    std::string escapeString( std::string_view text );

    uint64_t execute( const std::string& sql );
    uint64_t execute( uint32_t index, Mysql::Parameters parameters );
    Mysql::Result query( const std::string& sql );
    Mysql::Result query( uint32_t index, Mysql::Parameters parameters );
    std::optional< Mysql::Row > queryOne( const std::string& sql );
    std::optional< Mysql::Row > queryOne( uint32_t index, Mysql::Parameters parameters );

  protected:
    struct Session
    {
      std::unique_ptr< Mysql::Connection > connection;
      std::vector< std::unique_ptr< Mysql::PreparedStatement > > statements;
      template< typename Method >
      auto prepared( uint32_t index, Mysql::Parameters parameters, Method method );
    };

    // Standalone connections (Toolkit) use raw SQL and have no catalog.
    virtual void prepareStatements( Session& session ) {}
    const ConnectionFlags m_flags;

  private:
    friend class Transaction;
    bool ensureSession();
    std::string errorContext() const;

    const ConnectionInfo m_info;
    std::optional< Session > m_session;
    std::chrono::steady_clock::time_point m_lastActivity;

    template< typename Operation >
    auto run( Operation operation );
  };

  // A callback-scoped view of one session. Only transactional DML and buffered
  // reads belong here: MySQL implicitly commits DDL and transaction control.
  class Transaction
  {
  public:
    Transaction( const Transaction& ) = delete;
    Transaction& operator=( const Transaction& ) = delete;

    template< typename... Args >
    uint64_t execute( uint32_t index, const Args&... args )
    {
      return executePrepared( index, { args... } );
    }

    uint64_t execute( const std::string& sql );
    Mysql::Result query( const std::string& sql );
    std::optional< Mysql::Row > queryOne( const std::string& sql );

    template< typename... Args >
    Mysql::Result query( uint32_t index, const Args&... args )
    {
      return queryPrepared( index, { args... } );
    }

    template< typename... Args >
    std::optional< Mysql::Row > queryOne( uint32_t index, const Args&... args )
    {
      return queryOnePrepared( index, { args... } );
    }
    uint64_t lastInsertId() const { return m_session.connection->getInsertId(); }

  private:
    friend class DbConnection;
    explicit Transaction( DbConnection::Session& session ) : m_session( session ) {}
    template< typename Operation >
    auto run( Operation operation );
    uint64_t executePrepared( uint32_t index, Mysql::Parameters parameters );
    Mysql::Result queryPrepared( uint32_t index, Mysql::Parameters parameters );
    std::optional< Mysql::Row > queryOnePrepared( uint32_t index, Mysql::Parameters parameters );

    DbConnection::Session& m_session;
    bool m_failed = false;
  };
}
