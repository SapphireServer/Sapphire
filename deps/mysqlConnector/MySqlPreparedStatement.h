#pragma once

#include "MySqlStatement.h"
#include "MySqlTypes.h"
#include <initializer_list>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>

namespace Mysql
{
  class PreparedResultSet;

  // Text and binary data are borrowed only for the duration of execute/executeQuery.
  class Parameter
  {
  public:
    using Bytes = std::vector< uint8_t >;

    Parameter( std::nullptr_t ) : m_value( nullptr ) {}
    Parameter( const Bytes& bytes ) : m_value( &bytes ) {}
    Parameter( std::string_view text ) : m_value( text ) {}
    Parameter( const std::string& text ) : Parameter( std::string_view( text ) ) {}
    Parameter( const char* text ) : Parameter( std::string_view( text ) ) {}
    Parameter( double number ) : m_value( number ) {}

    template< typename T, std::enable_if_t< std::is_integral_v< T >, int > = 0 >
    Parameter( T number ) : m_value( static_cast< std::conditional_t< std::is_signed_v< T >, int64_t, uint64_t > >( number ) ) {}

    template< typename T, std::enable_if_t< std::is_enum_v< T >, int > = 0 >
    Parameter( T value ) : Parameter( static_cast< std::underlying_type_t< T > >( value ) ) {}

  private:
    friend class PreparedStatement;
    std::variant< std::nullptr_t, int64_t, uint64_t, double, std::string_view, const Bytes* > m_value;
  };

  using Parameters = std::initializer_list< Parameter >;

  class PreparedStatement final : public Statement
  {
  public:
    PreparedStatement( NativeStatementHandle stmt, std::shared_ptr< Connection > connection );
    ~PreparedStatement() override;

    bool execute( Parameters parameters );
    std::shared_ptr< PreparedResultSet > executeQuery( Parameters parameters );
    uint32_t errNo() override;

  private:
    friend class PreparedResultSet;
    struct Bindings;
    NativeStatementHandle m_pStmt;
    std::unique_ptr< Bindings > m_bindings;

    void run( Parameters parameters );
  };
}
