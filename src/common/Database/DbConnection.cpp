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
      session.connection = std::make_unique< Mysql::Connection >( m_info.host, m_info.user, m_info.password, options, m_info.port );
      session.connection->setSchema( m_info.database );
      prepareStatements( session );
      m_session = std::move( session );
      m_lastActivity = std::chrono::steady_clock::now();
      return true;
    }
    catch( const std::runtime_error& error )
    {
      Logger::error( "[DbConnection] Failed to open {}: {}", errorContext(), error.what() );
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

  std::string DbConnection::errorContext() const
  {
    return m_info.database + ( m_flags == CONNECTION_SYNC ? " (sync)" : " (async)" );
  }

  template< typename Method >
  auto DbConnection::Session::prepared( uint32_t index, Mysql::Parameters parameters, Method method )
  {
    if( index >= statements.size() || !statements[ index ] )
      throw Mysql::Error( "Statement not available on this connection: " + std::to_string( index ) );

    try
    {
      return std::invoke( method, *statements[ index ], parameters );
    }
    catch( const Mysql::Error& error )
    {
      throw Mysql::Error( "Statement " + std::to_string( index ), error );
    }
  }

  bool DbConnection::ensureSession()
  {
    // Avoid a ping round trip on the hot path. Recover before sending idle work.
    if( m_session && std::chrono::steady_clock::now() - m_lastActivity < std::chrono::seconds( 30 ) )
      return true;
    return ping();
  }

  template< typename Operation >
  auto DbConnection::run( Operation operation )
  {
    if( !ensureSession() )
      throw Mysql::Error( "Database unavailable: " + errorContext() );

    try
    {
      auto result = operation( *m_session );
      m_lastActivity = std::chrono::steady_clock::now();
      return result;
    }
    catch( const Mysql::Error& error )
    {
      // A lost response does not imply a failed write. Recover on the next call, never replay.
      if( !m_session->connection->ping() )
        close();
      throw Mysql::Error( errorContext(), error );
    }
  }

  void DbConnection::transaction( const TransactionWork& work ) try
  {
    if( !ensureSession() )
      throw Mysql::Error( "Cannot start transaction: database unavailable" );

    // Never reconnect between statements of the same transaction.
    auto& connection = *m_session->connection;
    try
    {
      connection.beginTransaction();
    }
    catch( const Mysql::Error& )
    {
      close();
      throw;
    }

    try
    {
      Transaction tx( *m_session );
      work.m_callback( tx );
      if( tx.m_failed )
        throw Mysql::Error( "Cannot commit a failed transaction" );
    }
    catch( ... )
    {
      try
      {
        connection.rollbackTransaction();
      }
      catch( const Mysql::Error& )
      {
        close();
      }
      throw;
    }

    try
    {
      connection.commitTransaction();
      m_lastActivity = std::chrono::steady_clock::now();
    }
    catch( const Mysql::Error& error )
    {
      close();
      throw Mysql::Error( "Commit failed, outcome unknown; not replayed", error );
    }
  }
  catch( const Mysql::Error& error )
  {
    throw Mysql::Error( errorContext(), error );
  }

  template< typename Operation >
  auto Transaction::run( Operation operation )
  {
    // Even if the callback catches a statement exception it must not commit
    // earlier writes or continue after a server-side rollback.
    if( m_failed )
      throw Mysql::Error( "Transaction already failed" );
    m_failed = true;
    auto result = operation();
    m_failed = false;
    return result;
  }

  uint64_t Transaction::executePrepared( uint32_t index, Mysql::Parameters parameters )
  {
    return run( [&] { return m_session.prepared( index, parameters, &Mysql::PreparedStatement::execute ); } );
  }

  uint64_t Transaction::execute( const std::string& sql )
  {
    return run( [&] { return m_session.connection->execute( sql ); } );
  }

  Mysql::Result Transaction::query( const std::string& sql )
  {
    return run( [&] { return m_session.connection->query( sql ); } );
  }

  std::optional< Mysql::Row > Transaction::queryOne( const std::string& sql )
  {
    return run( [&] { return m_session.connection->queryOne( sql ); } );
  }

  Mysql::Result Transaction::queryPrepared( uint32_t index, Mysql::Parameters parameters )
  {
    return run( [&] { return m_session.prepared( index, parameters, &Mysql::PreparedStatement::query ); } );
  }

  std::optional< Mysql::Row > Transaction::queryOnePrepared( uint32_t index, Mysql::Parameters parameters )
  {
    return run( [&] { return m_session.prepared( index, parameters, &Mysql::PreparedStatement::queryOne ); } );
  }

  std::string DbConnection::escapeString( std::string_view text )
  {
    if( !m_session && !open() )
      throw Mysql::Error( "Cannot escape text without a database connection: " + errorContext() );
    return m_session->connection->escapeString( text );
  }

  uint64_t DbConnection::execute( const std::string& sql )
  {
    return run( [&]( Session& session ) { return session.connection->execute( sql ); } );
  }

  uint64_t DbConnection::execute( uint32_t index, Mysql::Parameters parameters )
  {
    return run( [&]( Session& session ) { return session.prepared( index, parameters, &Mysql::PreparedStatement::execute ); } );
  }

  Mysql::Result DbConnection::query( const std::string& sql )
  {
    return run( [&]( Session& session ) { return session.connection->query( sql ); } );
  }

  Mysql::Result DbConnection::query( uint32_t index, Mysql::Parameters parameters )
  {
    return run( [&]( Session& session ) { return session.prepared( index, parameters, &Mysql::PreparedStatement::query ); } );
  }

  std::optional< Mysql::Row > DbConnection::queryOne( const std::string& sql )
  {
    return run( [&]( Session& session ) { return session.connection->queryOne( sql ); } );
  }

  std::optional< Mysql::Row > DbConnection::queryOne( uint32_t index, Mysql::Parameters parameters )
  {
    return run( [&]( Session& session ) { return session.prepared( index, parameters, &Mysql::PreparedStatement::queryOne ); } );
  }
}
