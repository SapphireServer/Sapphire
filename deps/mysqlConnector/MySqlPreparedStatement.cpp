#include "MySqlPreparedStatement.h"
#include "detail/MySqlCursor.h"
#include <limits>
#include <stdexcept>

namespace
{
  MYSQL_STMT* nativeStatement( Mysql::NativeStatementHandle handle )
  {
    return static_cast< MYSQL_STMT* >( handle );
  }

  void bindBuffer( MYSQL_BIND& bind, enum_field_types type, const void* data, size_t size )
  {
    if( size > std::numeric_limits< unsigned long >::max() )
      throw Mysql::Error( "MySQL parameter exceeds the native length limit" );

    bind.buffer_type = type;
    // The C API uses void* even for read-only input. Empty data is not SQL NULL.
    bind.buffer = const_cast< void* >( size ? data : "" );
    bind.buffer_length = static_cast< unsigned long >( size );
    bind.length = &bind.buffer_length;
  }

  template< typename T >
  void bindValue( MYSQL_BIND& bind, const T& value )
  {
    if constexpr( std::is_same_v< T, std::nullptr_t > )
      bind.buffer_type = MYSQL_TYPE_NULL;
    else if constexpr( std::is_same_v< T, std::string_view > )
      bindBuffer( bind, MYSQL_TYPE_STRING, value.data(), value.size() );
    else if constexpr( std::is_same_v< T, const Mysql::Parameter::Bytes* > )
      bindBuffer( bind, MYSQL_TYPE_BLOB, value->data(), value->size() );
    else
    {
      bind.buffer_type = std::is_same_v< T, double > ? MYSQL_TYPE_DOUBLE : MYSQL_TYPE_LONGLONG;
      bind.is_unsigned = std::is_unsigned_v< T >;
      bind.buffer = const_cast< T* >( &value );
    }
  }
}

namespace Mysql
{
  struct PreparedStatement::Bindings
  {
    explicit Bindings( MYSQL_STMT* stmt ) : inputs( mysql_stmt_param_count( stmt ) ) {}

    std::vector< MYSQL_BIND > inputs;
    detail::OutputBindings output;
  };

  PreparedStatement::PreparedStatement( NativeStatementHandle stmt, NativeConnectionHandle connection ) :
    m_connection( std::move( connection ) ), m_pStmt( stmt ), m_bindings( std::make_unique< Bindings >( nativeStatement( stmt ) ) )
  {
  }

  PreparedStatement::~PreparedStatement()
  {
    mysql_stmt_close( nativeStatement( m_pStmt ) );
  }

  void PreparedStatement::run( Parameters parameters )
  {
    auto* stmt = nativeStatement( m_pStmt );
    auto& inputs = m_bindings->inputs;
    if( parameters.size() != inputs.size() )
      throw Error( "Expected " + std::to_string( inputs.size() ) + " parameters, got " + std::to_string( parameters.size() ) );

    // Reuse storage, never bindings. No execution can inherit a previous value.
    size_t i = 0;
    for( const auto& parameter : parameters )
    {
      auto& bind = inputs[ i++ ];
      bind = {};
      std::visit( [&]( const auto& value ) { bindValue( bind, value ); }, parameter.m_value );
    }

    if( !inputs.empty() && mysql_stmt_bind_param( stmt, inputs.data() ) )
      throw Error( "MySQL bind", mysql_stmt_errno( stmt ), mysql_stmt_sqlstate( stmt ) );
    if( mysql_stmt_execute( stmt ) )
      throw Error( "MySQL execution", mysql_stmt_errno( stmt ), mysql_stmt_sqlstate( stmt ) );
  }

  uint64_t PreparedStatement::execute( Parameters parameters )
  {
    run( parameters );
    auto* stmt = nativeStatement( m_pStmt );
    if( mysql_stmt_field_count( stmt ) )
    {
      mysql_stmt_free_result( stmt );
      throw Error( "execute returned rows; use query instead" );
    }
    return mysql_stmt_affected_rows( stmt );
  }

  Result PreparedStatement::query( Parameters parameters )
  {
    run( parameters );
    return detail::Cursor( nativeStatement( m_pStmt ), m_bindings->output ).collect();
  }

  std::optional< Row > PreparedStatement::queryOne( Parameters parameters )
  {
    run( parameters );
    return detail::Cursor( nativeStatement( m_pStmt ), m_bindings->output ).one();
  }
}
