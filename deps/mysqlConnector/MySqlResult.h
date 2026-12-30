#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace Mysql
{
  class Error : public std::runtime_error
  {
  public:
    using std::runtime_error::runtime_error;
    Error( const char* operation, unsigned int code, const char* state );
    Error( const std::string& context, const Error& cause );
    unsigned int code() const { return m_code; }
    const std::string& sqlState() const { return m_state; }

  private:
    unsigned int m_code = 0;
    std::string m_state;
  };

  namespace detail
  {
    enum class Type { Bytes, Signed, Unsigned, Double, Bit };
    struct Field
    {
      std::string name;
      Type type;
    };
    struct Cell
    {
      uint32_t offset;
      uint32_t length; // UINT32_MAX means SQL NULL, not an empty value.
    };
    struct Rows
    {
      std::vector< Field > fields;
      std::vector< Cell > cells;
      std::vector< uint8_t > data;
    };
    class Cursor;
  }

  class Column
  {
  public:
    Column( size_t index ) : m_index( index ) {}
    Column( std::string_view name ) : m_name( name ) {}
    Column( const std::string& name ) : Column( std::string_view( name ) ) {}
    template< size_t N >
    Column( const char ( &name )[ N ] ) : Column( std::string_view( name, N - 1 ) ) {}

  private:
    friend class RowView;
    size_t m_index = 0;
    std::string_view m_name;
  };

  class ByteView
  {
  public:
    ByteView( const uint8_t* data, size_t size ) : m_data( data ), m_size( size ) {}
    const uint8_t* data() const { return m_data; }
    size_t size() const { return m_size; }
    bool empty() const { return m_size == 0; }
    const uint8_t* begin() const { return m_data; }
    const uint8_t* end() const { return m_data + m_size; }
    uint8_t operator[]( size_t index ) const { return m_data[ index ]; }

  private:
    const uint8_t* m_data;
    size_t m_size;
  };

  // Views borrow the owning Result or Row, never a statement or connection.
  class RowView
  {
  public:
    bool isNull( Column column ) const;
    std::string_view text( Column column ) const;
    ByteView blob( Column column ) const;

    template< typename T >
    T get( Column column ) const
    {
      const auto index = resolve( column );
      if constexpr( std::is_same_v< T, std::string > )
        return stringValue( index );
      else
      {
        static_assert( std::is_arithmetic_v< T > );
        if constexpr( std::is_floating_point_v< T > )
          return static_cast< T >( number< double >( index ) );
        else if constexpr( std::is_signed_v< T > )
          return static_cast< T >( number< int64_t >( index ) );
        else
          return static_cast< T >( number< uint64_t >( index ) );
      }
    }

    template< typename T, size_t N >
    void readBlob( Column column, std::array< T, N >& destination ) const
    {
      static_assert( std::is_trivially_copyable_v< T > );
      copyBlob( column, destination.data(), N * sizeof( T ) );
    }

    template< typename T, size_t N >
    void readBlob( Column column, T ( &destination )[ N ] ) const
    {
      static_assert( std::is_trivially_copyable_v< T > );
      copyBlob( column, destination, sizeof( destination ) );
    }

  private:
    friend class Row;
    friend class Result;
    RowView( const detail::Rows& rows, size_t offset ) : m_rows( &rows ), m_offset( offset ) {}
    size_t resolve( Column column ) const;
    std::string_view bytes( size_t index ) const;
    std::string stringValue( size_t index ) const;
    template< typename T > T number( size_t index ) const;
    void copyBlob( Column column, void* destination, size_t capacity ) const;

    const detail::Rows* m_rows;
    size_t m_offset;
  };

  class Row final : public RowView
  {
    friend class Result;
    explicit Row( std::unique_ptr< detail::Rows > rows ) : RowView( *rows, 0 ), m_owner( std::move( rows ) ) {}
    std::unique_ptr< detail::Rows > m_owner;
  };

  class Result
  {
  public:
    class Iterator
    {
    public:
      RowView operator*() const { return RowView( m_rows, m_offset ); }
      Iterator& operator++() { m_offset += m_rows.fields.size(); return *this; }
      bool operator!=( const Iterator& other ) const { return m_offset != other.m_offset; }

    private:
      friend class Result;
      Iterator( const detail::Rows& rows, size_t offset ) : m_rows( rows ), m_offset( offset ) {}
      const detail::Rows& m_rows;
      size_t m_offset;
    };

    bool empty() const { return m_rows->cells.empty(); }
    size_t size() const { return empty() ? 0 : m_rows->cells.size() / m_rows->fields.size(); }
    Iterator begin() const { return Iterator( *m_rows, 0 ); }
    Iterator end() const { return Iterator( *m_rows, m_rows->cells.size() ); }

  private:
    friend class detail::Cursor;
    explicit Result( std::unique_ptr< detail::Rows > rows ) : m_rows( std::move( rows ) ) {}
    std::optional< Row > takeFirst() &&
    {
      if( empty() )
        return std::nullopt;
      return Row( std::move( m_rows ) );
    }
    std::unique_ptr< detail::Rows > m_rows;
  };
}
