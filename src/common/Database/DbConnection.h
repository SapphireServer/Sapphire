#pragma once

#include "DbCommon.h"
#include <MySqlConnection.h>
#include <MySqlPreparedResultSet.h>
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

    bool execute( const std::string& sql );
    bool execute( uint32_t index, Mysql::Parameters parameters );
    std::shared_ptr< Mysql::ResultSet > query( const std::string& sql, bool streaming = false );
    std::shared_ptr< Mysql::PreparedResultSet > query( uint32_t index, Mysql::Parameters parameters );

  protected:
    struct Session
    {
      std::shared_ptr< Mysql::Connection > connection;
      std::vector< std::shared_ptr< Mysql::PreparedStatement > > statements;
      Mysql::PreparedStatement& statement( uint32_t index );
    };

    // Standalone connections (Toolkit) use raw SQL and have no catalog.
    virtual void prepareStatements( Session& session ) {}
    const ConnectionFlags m_flags;

  private:
    friend class Transaction;
    bool ensureSession();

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
    void execute( uint32_t index, const Args&... args )
    {
      executePrepared( index, { args... } );
    }

    void execute( const std::string& sql );
    std::shared_ptr< Mysql::ResultSet > query( const std::string& sql );
    uint64_t lastInsertId() const { return m_session.connection->getInsertId(); }

  private:
    friend class DbConnection;
    explicit Transaction( DbConnection::Session& session ) : m_session( session ) {}
    template< typename Operation >
    auto run( Operation operation );
    void executePrepared( uint32_t index, Mysql::Parameters parameters );

    DbConnection::Session& m_session;
    bool m_failed = false;
  };
}
