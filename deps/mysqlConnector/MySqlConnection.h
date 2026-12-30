#pragma once

#include <string>
#include <memory>
#include <cstdint>

#include "MySqlPreparedStatement.h"

namespace Mysql
{
  class Connection
  {
  public:
    Connection( const std::string& hostName, const std::string& userName, const std::string& password,
                const OptionMap& options = {}, uint16_t port = 3306 );
    Connection( const Connection& ) = delete;
    Connection& operator=( const Connection& ) = delete;

    bool ping();

    void setOption( Option option, const void* arg );
    void setOption( Option option, bool arg );
    void setOption( Option option, uint32_t arg );
    void setOption( Option option, const std::string& arg );

    void setAutoCommit( bool autoCommit );
    bool getAutoCommit();

    [[nodiscard]] std::string escapeString( std::string_view inData );

    void setSchema( const std::string& catalog );

    // Returns MySQL's affected-row count, including zero. Failures throw Error.
    uint64_t execute( const std::string& sql );
    Result query( const std::string& sql );
    std::optional< Row > queryOne( const std::string& sql );

    void beginTransaction();
    void commitTransaction();
    void rollbackTransaction();

    uint64_t getInsertId() const;

    std::unique_ptr< PreparedStatement > prepareStatement( const std::string& sql );

  private:
    void send( const std::string& sql );
    NativeConnectionHandle m_pRawCon;
  };
}
