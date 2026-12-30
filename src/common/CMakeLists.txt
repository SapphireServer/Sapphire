file( GLOB_RECURSE SOURCES
  *.cpp
  *.h
)

add_library( common ${SOURCES} )
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${SOURCES})

find_package( Threads REQUIRED )

target_link_libraries( common PUBLIC
  xivdat
  mysqlConnector
  mysql
  fastlz
  Threads::Threads
  DetourCrowd
  DetourTileCache
)

target_include_directories( common PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}"
  # NOTE: This is for #include <datReader/xxx>
  "${CMAKE_CURRENT_SOURCE_DIR}/../../deps"
)

# Add asio and spdlog as system includes to suppress pointless warnings
target_include_directories( common SYSTEM PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/../../deps/asio/asio/include"
  "${CMAKE_CURRENT_SOURCE_DIR}/../../deps/spdlog/include"
  "${CMAKE_CURRENT_SOURCE_DIR}/../../deps/nlohmann/include"
)

# Read-only integration check against a configured Sapphire schema.
add_executable( database_results_test EXCLUDE_FROM_ALL "${CMAKE_SOURCE_DIR}/tests/database/Results.cpp" )
target_link_libraries( database_results_test PRIVATE common )

# Exercises temporary tables and connection loss on the test's own sessions.
add_executable( database_transactions_test EXCLUDE_FROM_ALL "${CMAKE_SOURCE_DIR}/tests/database/Transactions.cpp" )
target_link_libraries( database_transactions_test PRIVATE common )

