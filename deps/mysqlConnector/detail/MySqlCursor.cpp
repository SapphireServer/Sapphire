#include "MySqlCursor.h"

namespace Mysql::detail
{
  static Error statementError( MYSQL_STMT* stmt, const char* operation )
  {
    return Error( operation, mysql_stmt_errno( stmt ), mysql_stmt_sqlstate( stmt ) );
  }

  static Type fieldType( const MYSQL_FIELD& field, bool prepared )
  {
    if( field.type == MYSQL_TYPE_BIT )
      return Type::Bit;
    if( !prepared )
      return Type::Bytes; // The text protocol already supplies the exact byte length.
    switch( field.type )
    {
      case MYSQL_TYPE_TINY:
      case MYSQL_TYPE_SHORT:
      case MYSQL_TYPE_LONG:
      case MYSQL_TYPE_INT24:
      case MYSQL_TYPE_LONGLONG:
      case MYSQL_TYPE_YEAR:
        return field.flags & UNSIGNED_FLAG ? Type::Unsigned : Type::Signed;
      case MYSQL_TYPE_FLOAT:
      case MYSQL_TYPE_DOUBLE:
        return Type::Double;
      default:
        return Type::Bytes;
    }
  }

  Cursor::Cursor( MYSQL* connection ) : m_connection( connection ),
    m_result( mysql_use_result( connection ), &mysql_free_result )
  {
    if( !m_result )
      throw Error( "Reading query metadata", mysql_errno( connection ), mysql_sqlstate( connection ) );
  }

  Cursor::Cursor( MYSQL_STMT* stmt, OutputBindings& output ) :
    m_statement( stmt, &mysql_stmt_free_result ),
    m_result( mysql_stmt_result_metadata( stmt ), &mysql_free_result ), m_output( &output )
  {
    if( !m_result )
      throw statementError( stmt, "Reading statement metadata" );

    const auto count = mysql_num_fields( m_result.get() );
    const auto* fields = mysql_fetch_fields( m_result.get() );
    output.buffers.resize( count );
    output.bindings.resize( count );
    for( unsigned int i = 0; i < count; ++i )
    {
      auto& buffer = output.buffers[ i ];
      auto& bind = output.bindings[ i ];
      bind = {};
      bind.buffer = buffer.bytes;
      bind.buffer_length = sizeof( buffer.bytes );
      bind.length = &buffer.length;
      bind.is_null = &buffer.isNull;
      bind.error = &buffer.error;
      switch( fieldType( fields[ i ], true ) )
      {
        case Type::Signed: bind.buffer_type = MYSQL_TYPE_LONGLONG; break;
        case Type::Unsigned: bind.buffer_type = MYSQL_TYPE_LONGLONG; bind.is_unsigned = true; break;
        case Type::Double: bind.buffer_type = MYSQL_TYPE_DOUBLE; break;
        case Type::Bit:
        case Type::Bytes: bind.buffer_type = MYSQL_TYPE_BLOB; break;
      }
    }
    if( mysql_stmt_bind_result( stmt, output.bindings.data() ) )
      throw statementError( stmt, "Binding result" );
  }

  bool Cursor::next()
  {
    if( m_statement )
    {
      const auto status = mysql_stmt_fetch( m_statement.get() );
      if( status == MYSQL_NO_DATA )
        return false;
      if( status != 0 && status != MYSQL_DATA_TRUNCATED )
        throw statementError( m_statement.get(), "Fetching prepared row" );
      return true;
    }

    m_row = mysql_fetch_row( m_result.get() );
    if( !m_row && mysql_errno( m_connection ) )
      throw Error( "Fetching row", mysql_errno( m_connection ), mysql_sqlstate( m_connection ) );
    return m_row != nullptr;
  }

  void Cursor::appendRow( Rows& rows )
  {
    const auto* lengths = m_row ? mysql_fetch_lengths( m_result.get() ) : nullptr;
    for( unsigned int i = 0; i < rows.fields.size(); ++i )
    {
      const auto* buffer = m_output ? &m_output->buffers[ i ] : nullptr;
      if( buffer ? buffer->isNull : !m_row[ i ] )
      {
        rows.cells.push_back( { 0, UINT32_MAX } );
        continue;
      }

      const auto type = rows.fields[ i ].type;
      const bool numeric = type == Type::Signed || type == Type::Unsigned || type == Type::Double;
      const auto length = numeric ? sizeof( uint64_t ) : ( buffer ? buffer->length : lengths[ i ] );
      const auto offset = rows.data.size();
      if( length >= UINT32_MAX || offset > UINT32_MAX - length )
        throw Error( "Query result exceeds 4 GiB" );
      rows.cells.push_back( { static_cast< uint32_t >( offset ), static_cast< uint32_t >( length ) } );
      if( buffer && length > sizeof( buffer->bytes ) )
      {
        // A variable-size field exceeded the scratch space. Fetch it straight into its final slot.
        rows.data.resize( offset + length );
        MYSQL_BIND bind{};
        bind.buffer_type = MYSQL_TYPE_BLOB;
        bind.buffer = rows.data.data() + offset;
        bind.buffer_length = static_cast< unsigned long >( length );
        unsigned long fetched = 0;
        BindBool truncated = false;
        bind.length = &fetched;
        bind.error = &truncated;
        if( mysql_stmt_fetch_column( m_statement.get(), &bind, i, 0 ) || truncated || fetched != length )
          throw statementError( m_statement.get(), "Fetching oversized column" );
      }
      else
      {
        if( buffer && buffer->error )
          throw Error( "MySQL result conversion lost data" );
        const auto* bytes = buffer ? buffer->bytes : reinterpret_cast< const uint8_t* >( m_row[ i ] );
        rows.data.insert( rows.data.end(), bytes, bytes + length );
      }
    }
  }

  Result Cursor::read( bool firstOnly )
  {
    auto rows = std::make_unique< Rows >();
    const auto count = mysql_num_fields( m_result.get() );
    const auto* fields = mysql_fetch_fields( m_result.get() );
    rows->fields.reserve( count );
    rows->cells.reserve( count );
    rows->data.reserve( count * sizeof( uint64_t ) );
    for( unsigned int i = 0; i < count; ++i )
      rows->fields.push_back( { fields[ i ].name, fieldType( fields[ i ], !!m_statement ) } );
    while( next() )
    {
      appendRow( *rows );
      if( firstOnly )
        break;
    }
    return Result( std::move( rows ) );
  }

  Result Cursor::collect()
  {
    return read( false );
  }

  std::optional< Row > Cursor::one()
  {
    return read( true ).takeFirst();
  }
}
