#pragma once

#include "DbCommon.h"
#include <MySqlConnection.h>
#include <MySqlPreparedResultSet.h>
#include <chrono>
#include <optional>

namespace Sapphire::Db
{
  enum ConnectionFlags
  {
    CONNECTION_ASYNC = 0x1,
    CONNECTION_SYNC = 0x2,
    CONNECTION_BOTH = CONNECTION_ASYNC | CONNECTION_SYNC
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
    const ConnectionInfo m_info;
    std::optional< Session > m_session;
    std::chrono::steady_clock::time_point m_lastActivity;

    template< typename Operation >
    auto run( Operation operation );
  };
}
