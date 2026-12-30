#pragma once

#include "MySqlNative.h"
#include "../MySqlResult.h"

namespace Mysql::detail
{
  struct OutputBindings
  {
    struct Buffer
    {
      alignas( uint64_t ) uint8_t bytes[ 128 ];
      unsigned long length;
      BindBool isNull;
      BindBool error;
    };
    std::vector< Buffer > buffers;
    std::vector< MYSQL_BIND > bindings;
  };

  // Native rows are valid only until the next fetch. Neither the cursor nor its
  // statement buffers escape the connector, even for an early queryOne return.
  class Cursor
  {
  public:
    explicit Cursor( MYSQL* connection );
    Cursor( MYSQL_STMT* statement, OutputBindings& output );
    Result collect();
    std::optional< Row > one();

  private:
    bool next();
    void appendRow( Rows& rows );
    Result read( bool firstOnly );

    MYSQL* m_connection = nullptr;
    std::unique_ptr< MYSQL_STMT, decltype( &mysql_stmt_free_result ) > m_statement{ nullptr, &mysql_stmt_free_result };
    std::unique_ptr< MYSQL_RES, decltype( &mysql_free_result ) > m_result{ nullptr, &mysql_free_result };
    OutputBindings* m_output = nullptr;
    MYSQL_ROW m_row = nullptr;
  };
}
