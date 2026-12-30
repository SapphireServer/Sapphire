#pragma once

#include <MySqlResult.h>
#include <algorithm>

namespace Sapphire::Db
{
  // The 2019 BINARY/VARBINARY -> BLOB migration preserved old column widths.
  // Only these flag sets may have a wider zero tail. Never drop a set flag.
  template< size_t N >
  void readCharacterFlags( const Mysql::RowView& row, std::string_view column,
                           std::array< uint8_t, N >& flags, size_t legacyWidth )
  {
    const auto bytes = row.blob( column );
    if( bytes.size() > N && ( bytes.size() > legacyWidth ||
        std::any_of( bytes.begin() + N, bytes.end(), []( uint8_t byte ) { return byte != 0; } ) ) )
      throw Mysql::Error( "Incompatible character flags in " + std::string( column ) +
                          ": " + std::to_string( bytes.size() ) + " bytes for " + std::to_string( N ) );

    const auto end = std::copy_n( bytes.begin(), std::min( N, bytes.size() ), flags.begin() );
    std::fill( end, flags.end(), 0 );
  }
}
