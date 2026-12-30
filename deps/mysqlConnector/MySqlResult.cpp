#include "MySqlResult.h"
#include <algorithm>
#include <charconv>
#include <cctype>

namespace Mysql
{
  Error::Error( const char* operation, unsigned int code, const char* state ) :
    std::runtime_error( std::string( operation ) + " failed (" + std::to_string( code ) + ", " + state + ")" ),
    m_code( code ), m_state( state )
  {
  }

  Error::Error( const std::string& context, const Error& cause ) :
    std::runtime_error( context + ": " + cause.what() ), m_code( cause.code() ), m_state( cause.sqlState() )
  {
  }

  size_t RowView::resolve( Column column ) const
  {
    if( column.m_index && column.m_index <= m_rows->fields.size() )
      return column.m_index - 1;
    if( !column.m_name.empty() )
    {
      const auto name = column.m_name;
      for( size_t i = 0; i < m_rows->fields.size(); ++i )
      {
        const auto& field = m_rows->fields[ i ].name;
        if( std::equal( field.begin(), field.end(), name.begin(), name.end(),
                        []( unsigned char a, unsigned char b ) { return std::tolower( a ) == std::tolower( b ); } ) )
          return i;
      }
      throw Error( "Unknown result column: " + std::string( name ) );
    }
    throw Error( "Result column out of range: " + std::to_string( column.m_index ) );
  }

  bool RowView::isNull( Column column ) const
  {
    return m_rows->cells[ m_offset + resolve( column ) ].length == UINT32_MAX;
  }

  std::string_view RowView::bytes( size_t index ) const
  {
    const auto& cell = m_rows->cells[ m_offset + index ];
    if( cell.length == UINT32_MAX || !cell.length )
      return "";
    return { reinterpret_cast< const char* >( m_rows->data.data() + cell.offset ), cell.length };
  }

  std::string_view RowView::text( Column column ) const
  {
    const auto index = resolve( column );
    if( m_rows->fields[ index ].type != detail::Type::Bytes )
      throw Error( "Expected text or binary data" );
    return bytes( index );
  }

  ByteView RowView::blob( Column column ) const
  {
    const auto value = text( column );
    return { reinterpret_cast< const uint8_t* >( value.data() ), value.size() };
  }

  void RowView::copyBlob( Column column, void* destination, size_t capacity ) const
  {
    const auto value = blob( column );
    if( value.size() > capacity )
      throw Error( "Database blob exceeds destination capacity" );
    if( !value.empty() )
      std::memcpy( destination, value.data(), value.size() );
    if( value.size() < capacity )
      std::memset( static_cast< uint8_t* >( destination ) + value.size(), 0, capacity - value.size() );
  }

  template< typename T >
  static T unpack( std::string_view bytes )
  {
    // The packed result buffer does not guarantee alignment.
    T value;
    std::memcpy( &value, bytes.data(), sizeof( value ) );
    return value;
  }

  template< typename T >
  T RowView::number( size_t index ) const
  {
    const auto value = bytes( index );
    if( value.empty() )
      return 0;
    switch( m_rows->fields[ index ].type )
    {
      case detail::Type::Signed: return static_cast< T >( unpack< int64_t >( value ) );
      case detail::Type::Unsigned: return static_cast< T >( unpack< uint64_t >( value ) );
      case detail::Type::Double: return static_cast< T >( unpack< double >( value ) );
      case detail::Type::Bit:
      {
        uint64_t bits = 0;
        for( unsigned char byte : value )
          bits = ( bits << 8 ) | byte;
        return static_cast< T >( bits );
      }
      case detail::Type::Bytes:
      {
        T parsed;
        const auto end = value.data() + value.size();
        const auto result = std::from_chars( value.data(), end, parsed );
        if( result.ec != std::errc{} || result.ptr != end )
          throw Error( "Invalid numeric result" );
        return parsed;
      }
    }
    throw Error( "Invalid result type" );
  }

  template int64_t RowView::number( size_t ) const;
  template uint64_t RowView::number( size_t ) const;
  template double RowView::number( size_t ) const;

  std::string RowView::stringValue( size_t index ) const
  {
    if( m_rows->cells[ m_offset + index ].length == UINT32_MAX )
      return {};
    switch( m_rows->fields[ index ].type )
    {
      case detail::Type::Signed: return std::to_string( number< int64_t >( index ) );
      case detail::Type::Bit:
      case detail::Type::Unsigned: return std::to_string( number< uint64_t >( index ) );
      case detail::Type::Double: return std::to_string( number< double >( index ) );
      case detail::Type::Bytes: return std::string( bytes( index ) );
    }
    throw Error( "Invalid result type" );
  }
}
