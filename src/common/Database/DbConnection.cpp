#include "DbConnection.h"
#include "Logging/Logger.h"
#include <stdexcept>

namespace Sapphire::Db
{
  DbConnection::DbConnection( const ConnectionInfo& info, ConnectionFlags flags ) :
    m_flags( flags ), m_info( info )
  {
  }

  bool DbConnection::open()
  {
    // Driver reconnect replaces the session without rebuilding its prepared statements.
    const Mysql::OptionMap options{
      { Mysql::Option::OptReconnect, "0" },
      { Mysql::Option::OptConnectTimeout, "5" },
      { Mysql::Option::SetCharsetName, "utf8" }
    };
    try
    {
      Session session;
      auto base = std::make_shared< Mysql::MySqlBase >();
      session.connection = base->connect( m_info.host, m_info.user, m_info.password, options, m_info.port );
      session.connection->setSchema( m_info.database );
      prepareStatements( session );
      m_session = std::move( session );
      m_lastActivity = std::chrono::steady_clock::now();
      return true;
    }
    catch( const std::runtime_error& error )
    {
      Logger::error( "[DbConnection] Failed to open {}: {}", m_info.database, error.what() );
      return false;
    }
  }

  void DbConnection::close()
  {
    m_session.reset();
  }

  bool DbConnection::ping()
  {
    if( !m_session || !m_session->connection->ping() )
    {
      close();
      return open();
    }
    m_lastActivity = std::chrono::steady_clock::now();
    return true;
  }

  Mysql::PreparedStatement& DbConnection::Session::statement( uint32_t index )
  {
    if( index >= statements.size() || !statements[ index ] )
      throw std::runtime_error( "Statement not available on this connection: " + std::to_string( index ) );
    return *statements[ index ];
  }

  template< typename Operation >
  auto DbConnection::run( Operation operation )
  {
    using Result = decltype( operation( *m_session ) );
    // Avoid a ping round trip on the hot path. Recover before sending idle work.
    if( ( !m_session || std::chrono::steady_clock::now() - m_lastActivity >= std::chrono::seconds( 30 ) ) && !ping() )
      return Result{};

    try
    {
      auto result = operation( *m_session );
      m_lastActivity = std::chrono::steady_clock::now();
      return result;
    }
    catch( const std::runtime_error& error )
    {
      // A lost response does not imply a failed write. Recover on the next call, never replay.
      if( !m_session->connection->ping() )
        close();
      Logger::error( "[DbConnection] {}: {}", m_info.database, error.what() );
      return Result{};
    }
  }

  std::string DbConnection::escapeString( std::string_view text )
  {
    if( !m_session && !open() )
      throw std::runtime_error( "Cannot escape text without a database connection" );
    return m_session->connection->escapeString( text );
  }

  bool DbConnection::execute( const std::string& sql )
  {
    return run( [&]( Session& session ) { return session.connection->createStatement()->execute( sql ); } );
  }

  bool DbConnection::execute( uint32_t index, Mysql::Parameters parameters )
  {
    return run( [&]( Session& session ) { return session.statement( index ).execute( parameters ); } );
  }

  std::shared_ptr< Mysql::ResultSet > DbConnection::query( const std::string& sql, bool streaming )
  {
    return run( [&]( Session& session ) { return session.connection->createStatement()->executeQuery( sql, streaming ); } );
  }

  std::shared_ptr< Mysql::PreparedResultSet > DbConnection::query( uint32_t index, Mysql::Parameters parameters )
  {
    return run( [&]( Session& session ) { return session.statement( index ).executeQuery( parameters ); } );
  }
}
