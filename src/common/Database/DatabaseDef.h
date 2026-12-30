#pragma once

#include "Database/ZoneDbConnection.h"
#include "Database/DbWorkerPool.h"

extern Sapphire::Db::DbWorkerPool< Sapphire::Db::ZoneDbConnection > g_charaDb;

