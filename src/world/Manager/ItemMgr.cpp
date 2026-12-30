#include "ItemMgr.h"

#include "Inventory/Item.h"
#include <Network/CommonActorControl.h>

#include <Exd/ExdData.h>
#include <Database/DatabaseDef.h>
#include <Service.h>

using namespace Sapphire;
using namespace Sapphire::World::Manager;

bool ItemMgr::isArmory( uint16_t containerId )
{
  return
    containerId == Common::ArmoryBody ||
    containerId == Common::ArmoryEar ||
    containerId == Common::ArmoryFeet ||
    containerId == Common::ArmoryHand ||
    containerId == Common::ArmoryHead ||
    containerId == Common::ArmoryLegs ||
    containerId == Common::ArmoryMain ||
    containerId == Common::ArmoryOff ||
    containerId == Common::ArmoryRing ||
    containerId == Common::ArmoryWaist ||
    containerId == Common::ArmoryWrist ||
    containerId == Common::ArmorySoulCrystal;
}


uint16_t ItemMgr::getCharaEquipSlotCategoryToArmoryId( uint8_t slotId )
{

  switch( slotId )
  {
    case Common::CharaHead:
      return Common::ArmoryHead;

    case Common::CharaBody:
    case Common::BodyDisallowHead:
    case Common::BodyDisallowHandsLegsFeet:
    case Common::BodyDisallowAll:
    case Common::BodyDisallowHands:
    case Common::BodyDisallowLegsFeet:
      return Common::ArmoryBody;

    case Common::CharaEars:
      return Common::ArmoryEar;

    case Common::CharaFeet:
      return Common::ArmoryFeet;

    case Common::CharaHands:
      return Common::ArmoryHand;

    case Common::CharaLegs:
    case Common::LegsDisallowFeet:
      return Common::ArmoryLegs;

    case Common::CharaMainHand:
    case Common::MainTwoHandedWeapon:
    case Common::MainOrOffHand:
      return Common::ArmoryMain;

    case Common::CharaOffHand:
      return Common::ArmoryOff;

    case Common::CharaRing:
      return Common::ArmoryRing;

    case Common::CharaWaist:
      return Common::ArmoryWaist;

    case Common::CharaWrist:
      return Common::ArmoryWrist;

    case Common::CharaNeck:
      return Common::ArmoryNeck;

    case Common::CharaSoulCrystal:
      return Common::ArmorySoulCrystal;

    default:
      return 0;
  }
}


bool ItemMgr::isEquipment( uint16_t containerId )
{
  return containerId == Common::GearSet0;
}

bool ItemMgr::isOneHandedWeapon( Common::ItemUICategory weaponCategory )
{
  switch( weaponCategory )
  {
    case Common::ItemUICategory::AlchemistsPrimaryTool:
    case Common::ItemUICategory::ArmorersPrimaryTool:
    case Common::ItemUICategory::BotanistsPrimaryTool:
    case Common::ItemUICategory::CulinariansPrimaryTool:
    case Common::ItemUICategory::OnehandedConjurersArm:
    case Common::ItemUICategory::CarpentersPrimaryTool:
    case Common::ItemUICategory::FishersPrimaryTool:
    case Common::ItemUICategory::GladiatorsArm:
    case Common::ItemUICategory::GoldsmithsPrimaryTool:
    case Common::ItemUICategory::LeatherworkersPrimaryTool:
    case Common::ItemUICategory::MinersPrimaryTool:
    case Common::ItemUICategory::OnehandedThaumaturgesArm:
    case Common::ItemUICategory::WeaversPrimaryTool:
    case Common::ItemUICategory::BlacksmithsPrimaryTool:
      return true;
    default:
      return false;
  }
}

ItemPtr ItemMgr::loadItem( uint64_t uId )
{
  auto& exdData = Common::Service< Data::ExdData >::ref();
  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();

  //  1 catalogId, 2 stack, 3 reservedFlag, 4 signatureId, 5 flags, 6 durability, 7 refine, 8 materia_0, 9 materia_1,
  //  10 materia_2, 11 materia_3, 12 materia_4, 13 stain, 14 pattern, 15 buffer_0, 16 buffer_1, 17 buffer_2,
  //  18 buffer_3, 19 buffer_4
  auto itemRes = db.queryOne( Db::CHARA_ITEMGLOBAL_SELECT, uId );
  if( !itemRes )
    return nullptr;

  // SQL errors propagate, only item construction failures yield no item
  auto catalogId = itemRes->get< uint32_t >( 1 );
  auto stackSize = itemRes->get< uint32_t >( 2 );
  bool isHq = itemRes->get< uint32_t >( 5 ) != 0;
  auto durability = itemRes->get< int16_t >( 6 );
  auto stain = itemRes->get< uint16_t >( 13 );
  auto pattern = itemRes->get< uint32_t >( 14 );

  try
  {
    auto itemInfo = exdData.getRow< Excel::Item >( catalogId );

    ItemPtr pItem = make_Item( uId,
                               catalogId,
                               isHq );

    pItem->setStackSize( stackSize );
    pItem->setStain( stain );
    pItem->setPattern( pattern );
    pItem->setDurability( durability );
    pItem->setGlamModelIds();

    return pItem;
  }
  catch( ... )
  {
    return nullptr;
  }
}


Common::ContainerType ItemMgr::getContainerType( uint32_t containerId )
{
  if( containerId < 5 )
  {
    return Common::Bag;
  }
  else if( containerId < 2000 )
  {
    return Common::GearSet;
  }
  else if( containerId < 3200 )
  {
    return Common::CurrencyCrystal;
  }
  else if( containerId < 3600 )
  {
    return Common::Armory;
  }
  else
  {
    return Common::Unknown;
  }
}

uint64_t ItemMgr::getNextUId()
{
  // todo: fix crosstalk bug here, we're possibly creating two items of the same id
  uint64_t charId;

  auto& db = Common::Service< Db::DbWorkerPool< Db::ZoneDbConnection > >::ref();
  auto pQR = db.queryOne( "SELECT MAX(ItemId) FROM charaglobalitem" );

  if( !pQR )
    return 0x00500001;

  charId = pQR->get< uint64_t >( 1 ) + 1;
  if( charId < 0x00500001 )
    return 0x00500001;

  return charId;
}
