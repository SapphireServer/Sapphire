#include <ScriptObject.h>
#include <Territory/InstanceContent.h>
#include <Random/RNGMgr.h>

#include <Actor/EventObject.h>
#include <Actor/Player.h>
#include <Actor/BNpc.h>

#include <Encounter/Encounter.h>
#include <Encounter/TimelinePack.h>

#include <WorldServer.h>

#include <Network/GamePacket.h>
#include <Network/GameConnection.h>
#include <Network/PacketDef/Zone/ServerZoneDef.h>

#include <nlohmann/json.hpp>

#include <datReader/DatCategories/bg/lgb.h>

using namespace Sapphire;
using namespace Sapphire::Network::Packets;
using namespace Sapphire::Network::Packets::WorldPackets;
using namespace Sapphire::World::Encounter;

class Sastasha :
  public Sapphire::ScriptAPI::InstanceContentScript
{
private:
  enum Corals : int
  {
    Blue = 2000213,
    Red = 2000214,
    Green = 2000215
  };

  enum Variables : uint8_t
  {
    Coral = 0,
    Shortcut = 1,

    UnnaturalRipples = 2,
    UnnaturalRipples2 = 3,
    UnnaturalRipples3 = 4,
    UnnaturalRipples4 = 5,

    CurrEncounterId = 6
  };

  enum Sequence : uint8_t
  {
    Seq1 = 1,
    Seq2 = 3,
    Seq3 = 7,
    Seq4 = 23,
    Seq5 = 31,
    SeqFinish = 255
  };

  static constexpr auto EventActionTouch = 24;
  static constexpr auto EventActionShort = 15;


  static constexpr uint32_t BGM_NORMAL{ 35 };               // From the Depths
  static constexpr uint32_t BGM_ENCOUNTER_BOSS{ 37 };       // A Fine Death
  static constexpr uint32_t BGM_ENCOUNTER_FINAL_BOSS{ 38 }; // Nemesis

  static constexpr uint32_t ENCOUNTER_CHOPPER{ 1 };
  static constexpr uint32_t PLACENAME_CATTERY{ 662 };
  static constexpr uint32_t BOSS_CHOPPER{ 4035011 };
  static constexpr uint32_t HP_CHOPPER{ 400 };

  static constexpr uint32_t ENCOUNTER_RAMBADE{ 2 };
  static constexpr uint32_t PLACENAME_RAMBADE{ 663 };
  static constexpr uint32_t BOSS_MADISON{ 3988325 };
  static constexpr uint32_t BOSS_MADISON_PET{ 4192074 };
  static constexpr uint32_t HP_MADISON{ 600 };

  static constexpr uint32_t ENCOUNTER_RAMBADE_2{ 3 };
  static constexpr uint32_t PLACENAME_RAMBADE_2{ 670 };
  static constexpr uint32_t BOSS_MADISON_2{ 4035056 };
  static constexpr uint32_t HP_MADISON_2{ 800 };

  static constexpr uint32_t ENCOUNTER_DENN{ 4 };
  static constexpr uint32_t PLACENAME_SULTANAS_LAP{ 672 };
  static constexpr uint32_t BOSS_DENN{ 3978771 };
  static constexpr uint32_t HP_DENN{ 1000 };

  // The Cattery
  static constexpr float POPRANGE_4033741[ 4 ] = { 74.695801f, 29.641500f, -50.012428f, -0.759668f };

  // The Rambade
  static constexpr float POPRANGE_4033745[ 4 ] = { -24.229860f, 21.561069f, 51.027889f, -0.795675f };

  // The Rambade
  static constexpr float POPRANGE_4165184[ 4 ] = { -181.568298f, 6.235275f, 239.162201f, -0.795675f }; 

  // < groupName, vector< layoutId > >
  // todo: use this to track which trash groups need to drop eobj etc
  std::map< std::string, std::vector< uint32_t > > trashGroups;

public:
  Sastasha() :
    Sapphire::ScriptAPI::InstanceContentScript( 4 )
  { }

  static World::Encounter::EncounterDefinition makeChopperEncounterDef()
  {
    EncounterDefinition def;
    def.key = "Chopper";
    def.timeline = "dungeons/sastasha/Chopper";

    def.shape = EncounterShape::POLYGON;
    def.shapeFileName = "dungeons/sastasha/Chopper";

    // { { uint32_t layoutId, uint32_t hp, Common::BNpcType type, Entity::BNpcFlag flag, EncounterBNpcCompletionRole role } }
    def.participants = {
      { BOSS_CHOPPER, HP_CHOPPER, Common::BNpcType::Enemy, Entity::BNpcFlag::NoRoam, EncounterBNpcCompletionRole::Required }
    };
    // { { std::string name, uint32_t baseId, uint32_t boundInstanceId, uint32_t instanceId, uint8_t state, Common::Vector3 pos, float scale, float rotation, uint8_t permissionInvisibility,
    //     uint32_t animation, bool collisionDefaultEnabled EncounterEntityRemoveFlag removeFlag } }
    def.entrances = {
      { "sgvf_w_lvd_b0250", 2001504, 4323996, 4036038, 4, { 94.597588f, 26.865030f, -68.584061f }, 1.000000f, 0.000000f, 1, 0, false, EncounterEntityRemoveFlag::OnSuccess }
    };
    def.exits = { {} };

    def.hasLockout = true;
    def.placeName = PLACENAME_CATTERY;
    def.bgmInCombat = BGM_ENCOUNTER_BOSS;
    def.bgmToRestore = BGM_NORMAL;

    return def;
  }

  static World::Encounter::EncounterDefinition makeMadisonEncounterDef()
  {
    EncounterDefinition def;
    def.key = "Madison";
    def.timeline = "dungeons/sastasha/Madison";

    def.shape = EncounterShape::POLYGON;
    def.shapeFileName = "dungeons/sastasha/Madison";

    // { { uint32_t layoutId, uint32_t hp, Common::BNpcType type, Entity::BNpcFlag flag, EncounterBNpcCompletionRole role } }
    def.participants = {
      { BOSS_MADISON, HP_MADISON, Common::BNpcType::Enemy, Entity::BNpcFlag::NoRoam, EncounterBNpcCompletionRole::Required },
      { BOSS_MADISON_PET, HP_MADISON, Common::BNpcType::Enemy, Entity::BNpcFlag::NoRoam | Entity::BNpcFlag::Untargetable, EncounterBNpcCompletionRole::None }
    };
    // { { std::string name, uint32_t baseId, uint32_t boundInstanceId, uint32_t instanceId, uint8_t state, Common::Vector3 pos, float scale, float rotation, uint8_t permissionInvisibility,
    //     uint32_t animation, bool collisionDefaultEnabled EncounterEntityRemoveFlag removeFlag } }
    def.entrances = {
      { "unknown_1", 2001506, 3653862, 4056797, 4, { -9.239832f, 24.789940f, 35.778252f }, 0.991760f, 0.000048f, 1, 0, false, EncounterEntityRemoveFlag::OnSuccess }
    };
    def.exits = {
      { "Rambadedoor", 2000225, 3653865, 3281037, 4, { -35.299999f, 24.000000f, 60.799999f }, 1.000000f, -2.007129f, 0, 0, true, EncounterEntityRemoveFlag::None }
    };

    def.hasLockout = true;
    def.placeName = PLACENAME_RAMBADE;
    def.bgmInCombat = BGM_ENCOUNTER_BOSS;
    def.bgmToRestore = BGM_NORMAL;

    return def;
  }

  static World::Encounter::EncounterDefinition makeMadison2EncounterDef()
  {
    EncounterDefinition def;
    def.key = "Madison2";
    def.timeline = "dungeons/sastasha/Madison2";

    def.shape = EncounterShape::POLYGON;
    def.shapeFileName = "dungeons/sastasha/Madison2";

    // { { uint32_t layoutId, uint32_t hp, Common::BNpcType type, Entity::BNpcFlag flag, EncounterBNpcCompletionRole role } }
    def.participants = {
      { BOSS_MADISON_2, HP_MADISON_2, Common::BNpcType::Enemy, Entity::BNpcFlag::NoRoam, EncounterBNpcCompletionRole::Required }
    };
    // { { std::string name, uint32_t baseId, uint32_t boundInstanceId, uint32_t instanceId, uint8_t state, Common::Vector3 pos, float scale, float rotation, uint8_t permissionInvisibility,
    //     uint32_t animation, bool collisionDefaultEnabled EncounterEntityRemoveFlag removeFlag } }
    def.entrances = {
      { "sgbg_s1d1_m1_sht1_1", 2001539, 3653864, 4036041, 4, { -158.560898f, 8.099012f, 214.344803f }, 0.991760f, 0.000048f, 1, 0, false, EncounterEntityRemoveFlag::OnSuccess }
    };
    def.onInitEObjList = {
      { "sgbg_s1d1_m1_pri1", 2000235, 3656262, 3281178, 4, { -156.500000f, 8.600000f, 252.500000f }, 1.000000f, 1.134464f, 0, 0, true, EncounterEntityRemoveFlag::None }
    };
    def.exits = {
      { "Rambadedoor_1", 2000236, 3655908, 3281175, 4, { -190.000000f, 7.000000f, 252.000000f }, 1.000000f, -2.443461f, 0, 0, true, EncounterEntityRemoveFlag::None }
    };
    def.hasLockout = true;
    def.placeName = PLACENAME_RAMBADE_2;
    def.bgmInCombat = BGM_ENCOUNTER_BOSS;
    def.bgmToRestore = BGM_NORMAL;

    return def;
  }

  static World::Encounter::EncounterDefinition makeDennEncounterDef()
  {
    EncounterDefinition def;
    def.key = "Denn";
    def.timeline = "dungeons/sastasha/Denn";

    def.shape = EncounterShape::POLYGON;
    def.shapeFileName = "dungeons/sastasha/Denn";

    //{ { uint32_t layoutId, uint32_t hp, Common::BNpcType type, Entity::BNpcFlag flag, EncounterBNpcCompletionRole role } }
    def.participants = {
      { BOSS_DENN, HP_DENN, Common::BNpcType::Enemy, Entity::BNpcFlag::NoRoam, EncounterBNpcCompletionRole::Required }
    };
    // { { std::string name, uint32_t baseId, uint32_t boundInstanceId, uint32_t instanceId, uint8_t state, Common::Vector3 pos, float scale, float rotation, uint8_t permissionInvisibility,
    //     uint32_t animation, bool collisionDefaultEnabled EncounterEntityRemoveFlag removeFlag } }
    def.entrances = {
      { "sgpl_s1d1_bosswall", 2001508, 4236989, 4036045, 4, { -303.983612f, 5.576412f, 276.214111f }, 1.000000f, 0.000000f, 1, 0, false, EncounterEntityRemoveFlag::OnSuccess }
    };
    def.onInitEObjList = {
            { "Unnaturalripples", 2000405, 3992454, 3741845, 4, { -301.973206f, 6.500000f, 300.029388f }, 0.991789f, 0.000048f, 0, 10, false, EncounterEntityRemoveFlag::None },
            { "Unnaturalripples_1", 2000406, 3992452, 3741894, 4, { -302.037598f, 6.500000f, 336.047302f }, 1.000000f, 0.000000f, 0, 10, false, EncounterEntityRemoveFlag::None },
            { "Unnaturalripples_2", 2000407, 3992449, 3741895, 4, { -338.036499f, 6.500000f, 300.206512f }, 0.991789f, 0.000048f, 0, 10, false, EncounterEntityRemoveFlag::None },
            { "Unnaturalripples_3", 2000408, 3992453, 3741897, 4, { -337.929596f, 6.500000f, 335.975311f }, 1.000000f, 0.000000f, 0, 10, false, EncounterEntityRemoveFlag::None }
    };

    def.hasLockout = true;
    def.placeName = PLACENAME_SULTANAS_LAP;
    def.bgmInCombat = BGM_ENCOUNTER_FINAL_BOSS;
    def.bgmToRestore = BGM_NORMAL;

    return def;
  }

  void onInit( InstanceContent& instance ) override
  {
    // Random coral
    auto& RNGMgr = Common::Service< Common::Random::RNGMgr >::ref();
    instance.setCustomVar( Coral, RNGMgr.getRandGenerator< uint32_t >( Corals::Blue, Corals::Green ).next() );

    switch( instance.getCustomVar( Coral ) )
    {
      case Corals::Blue:
        instance.addEObj( "Bloodymemo", 2000212, 0, 4072691, 4, { 320.812988f, 47.862450f, -130.776306f }, 0.600000f, -0.898762f, 0 );
        break;
      case Corals::Red:
        instance.addEObj( "Bloodymemo", 2001548, 0, 4072692, 4, { 320.812988f, 47.862450f, -130.776306f }, 0.600000f, -0.898762f, 0 );
        break;
      case Corals::Green:
        instance.addEObj( "Bloodymemo", 2001549, 0, 4072693, 4, { 320.812988f, 47.862450f, -130.776306f }, 0.600000f, -0.898762f, 0 );
        break;
    }

    Entity::EventObjectPtr pEObj;

    pEObj = instance.addEObj( "unknown_0", 2000211, 0, 3280858, 4, { 367.827087f, 47.400051f, -226.694305f }, 4.714991f, 0.000432f, 0 );

    pEObj = instance.addEObj( "Bluecoralformation", 2000213, 3668215, 3280868, 4, { 75.869797f, 35.101421f, -32.537209f }, 0.930753f, 0.000240f, 0 );
    // States -> hide (mask: 1) show (mask: 2)

    pEObj = instance.addEObj( "Redcoralformation", 2000214, 3668214, 3280879, 4, { 88.769371f, 31.135691f, -40.869640f }, 0.930753f, 0.000240f, 0 );
    // States -> hide (mask: 1) show (mask: 2)

    pEObj = instance.addEObj( "Greencoralformation", 2000215, 3668216, 3280932, 4, { 64.988159f, 33.672821f, -56.690559f }, 0.991789f, 0.000048f, 0 );
    // States -> hide (mask: 1) show (mask: 2)

    pEObj = instance.addEObj( "Inconspicuousswitch", 2000216, 3653858, 3280956, 4, { 62.907951f, 33.969521f, -31.172279f }, 1.000000f, -1.396264f, 0 );
    // States -> out (mask: 1) in (mask: 2)
    pEObj->setPermissionInvisibility( 7 );

    pEObj = instance.addEObj( "Hiddendoor", 2000217, 3653517, 3280959, 4, { 59.000000f, 32.000000f, -35.000000f }, 1.000000f, -2.007129f, 0 );
    pEObj->addCollisionBox( { 0.000000, 7.016666, 0.053328 }, { 0.000000, -0.000000, 0.000000 }, 8.800000, 7.718333, 0.738304 );
    pEObj->setCollisionEnabled( true );
    pEObj->toggleNameHidden( true );

    pEObj = instance.addEObj( "Rambadedoor", 2000225, 3653865, 3281037, 4, { -35.299999f, 24.000000f, 60.799999f }, 1.000000f, -2.007129f, 0 );
    pEObj->addCollisionBox( { 0.000000, 5.043749, 0.000000 }, { 0.000000, -0.000000, 0.000000 }, 7.260001, 5.795626, 0.300003 );
    pEObj->setCollisionEnabled( true );

    pEObj = instance.addEObj( "Captainsquarters", 2000227, 3687697, 3281045, 4, { -95.044670f, 20.513069f, 172.039597f }, 0.991789f, 0.000048f, 0 );
    pEObj->addCollisionBox( { 0.000000, 3.074062, 0.000000 }, { 0.000000, -0.000000, 0.000000 }, 3.715981, 3.381584, 0.490808 );
    pEObj->setCollisionEnabled( true );

    pEObj = instance.addEObj( "WaveriderGate", 2000231, 3655909, 3281133, 4, { -130.600006f, 16.000000f, 156.800003f }, 1.000000f, -2.007129f, 0 );
    pEObj->addCollisionBox( { 0.000000, 5.043749, 0.000000 }, { 0.000000, -0.000000, 0.000000 }, 7.260001, 5.795626, 0.300003 );
    pEObj->setCollisionEnabled( true );

    pEObj = instance.addEObj( "TheHole", 2000232, 3656260, 3281161, 4, { -36.000000f, 16.500000f, 163.300003f }, 1.000000f, 1.047198f, 0 );
    pEObj->addCollisionBox( { 0.000000, 5.625000, 0.000000 }, { 0.000000, -0.000000, 0.000000 }, 7.590004, 6.187500, 0.525011 );
    pEObj->setCollisionEnabled( true );

    pEObj = instance.addEObj( "Rambadedoor_1", 2000236, 3655908, 3281175, 4, { -190.000000f, 7.000000f, 252.000000f }, 1.000000f, -2.443461f, 0 );
    pEObj->addCollisionBox( { 0.000000, 5.043749, 0.000000 }, { 0.000000, -0.000000, 0.000000 }, 7.260001, 5.795626, 0.300003 );
    pEObj->setCollisionEnabled( true );

    pEObj = instance.addEObj( "sgbg_s1d1_m1_pri1", 2000235, 3656262, 3281178, 4, { -156.500000f, 8.600000f, 252.500000f }, 1.000000f, 1.134464f, 0 );
    pEObj->addCollisionBox( { 0.000000, 5.625000, 0.000000 }, { 0.000000, -0.000000, 0.000000 }, 7.590004, 6.187500, 0.525011 );
    pEObj->setCollisionEnabled( true );

    pEObj = instance.addEObj( "Exit", 2000139, 0, 3281180, 4, { -314.279114f, 5.630589f, 348.735596f }, 0.900235f, 0.000336f, 0 );
    // States -> vf_htras1_on (mask: 1) vf_htras1_of (mask: 2)

    pEObj = instance.addEObj( "Giantclam", 2000222, 4208408, 3284776, 4, { 181.170303f, 32.104599f, -128.069000f }, 0.991789f, -0.862350f, 0 );
    // States -> vf_kai_off (mask: 1) vf_kai_on (mask: 2) vf_kai_pop (mask: 4) close_open (mask: 8) open_close (mask: 16)

    pEObj = instance.addEObj( "WaveriderGatekey", 2000255, 0, 3332312, 4, { -95.515343f, 20.000000f, 177.197800f }, 1.000000f, 0.000000f, 0 );

    pEObj = instance.addEObj( "KeytotheHole", 2000256, 0, 3332313, 4, { -38.076599f, 17.232731f, 158.839401f }, 0.991760f, 1.561760f, 0 );

    pEObj = instance.addEObj( "sgbg_s1d1_p1_shel1", 2000260, 4208409, 3424283, 4, { 166.318695f, 30.735420f, -128.312103f }, 0.991789f, 0.481030f, 0 );
    // States -> vf_kai_off (mask: 1) vf_kai_on (mask: 2) vf_kai_pop (mask: 4) close_open (mask: 8) open_close (mask: 16)

    pEObj = instance.addEObj( "sgbg_s1d1_p1_shel1_1", 2000261, 4208410, 3425471, 4, { 158.800598f, 28.586321f, -76.340927f }, 0.991789f, 1.471638f, 0 );
    // States -> vf_kai_off (mask: 1) vf_kai_on (mask: 2) vf_kai_pop (mask: 4) close_open (mask: 8) open_close (mask: 16)

    pEObj = instance.addEObj( "sgbg_s1d1_p1_shel1_2", 2000262, 4208411, 3425472, 4, { 125.463402f, 29.260550f, -51.934608f }, 0.991789f, -0.375975f, 0 );
    // States -> vf_kai_off (mask: 1) vf_kai_on (mask: 2) vf_kai_pop (mask: 4) close_open (mask: 8) open_close (mask: 16)

    pEObj = instance.addEObj( "sgbg_s1d1_p1_shel1_3", 2000263, 4208412, 3425473, 4, { 126.070198f, 28.913260f, -99.908722f }, 1.000000f, 0.020540f, 0 );
    // States -> vf_kai_off (mask: 1) vf_kai_on (mask: 2) vf_kai_pop (mask: 4) close_open (mask: 8) open_close (mask: 16)

    pEObj = instance.addEObj( "sgbg_s1d1_p1_shel1_4", 2000264, 4208413, 3425474, 4, { 97.055313f, 27.081551f, -70.264381f }, 0.991789f, -0.618915f, 0 );
    // States -> vf_kai_off (mask: 1) vf_kai_on (mask: 2) vf_kai_pop (mask: 4) close_open (mask: 8) open_close (mask: 16)

    pEObj = instance.addEObj( "Unnaturalripples", 2000405, 3992454, 3741845, 4, { -301.973206f, 6.500000f, 300.029388f }, 0.991789f, 0.000048f, 0 );
    // States -> open (mask: 1) close (mask: 2) vfx_on (mask: 4) vfx_off (mask: 8)

    pEObj = instance.addEObj( "Unnaturalripples_1", 2000406, 3992452, 3741894, 4, { -302.037598f, 6.500000f, 336.047302f }, 1.000000f, 0.000000f, 0 );
    // States -> open (mask: 1) close (mask: 2) vfx_on (mask: 4) vfx_off (mask: 8)

    pEObj = instance.addEObj( "Unnaturalripples_2", 2000407, 3992449, 3741895, 4, { -338.036499f, 6.500000f, 300.206512f }, 0.991789f, 0.000048f, 0 );
    // States -> open (mask: 1) close (mask: 2) vfx_on (mask: 4) vfx_off (mask: 8)

    pEObj = instance.addEObj( "Unnaturalripples_3", 2000408, 3992453, 3741897, 4, { -337.929596f, 6.500000f, 335.975311f }, 1.000000f, 0.000000f, 0 );
    // States -> open (mask: 1) close (mask: 2) vfx_on (mask: 4) vfx_off (mask: 8)

    pEObj = instance.addEObj( "Shortcut", 2000700, 0, 4033735, 4, { 344.705688f, 43.781551f, -217.365997f }, 0.991760f, 0.000048f, 0 );
    pEObj->setPermissionInvisibility( 7 );

    pEObj = instance.addEObj( "sgvf_w_lvd_b0250", 2001504, 4323996, 4036038, 4, { 94.597588f, 26.865030f, -68.584061f }, 1.000000f, 0.000000f, 0 );
    // States -> vf_bextwall_on (mask: 1) vf_bextwall_of (mask: 2)
    pEObj->addCollisionBox( { 0.000000, 2.500000, 0.000000 }, { 0.000000, -0.000000, 0.000000 }, 15.000000, 4.000000, 0.750000 );
    pEObj->setPermissionInvisibility( 7 );

    pEObj = instance.addEObj( "sgvf_w_lvd_b0249", 2001505, 4323997, 4036039, 4, { 95.510597f, 26.620729f, -67.853653f }, 1.000000f, 0.000000f, 0 );
    // States -> vf_line_on (mask: 1) vf_line_of (mask: 2)

    pEObj = instance.addEObj( "sgbg_s1d1_m1_sht1_1", 2001539, 3653864, 4036041, 4, { -158.560898f, 8.099012f, 214.344803f }, 0.991760f, 0.000048f, 0 );
    // States -> open (mask: 1) close (mask: 2)
    pEObj->addCollisionBox( { 0.013983, 2.979504, 0.000000 }, { 0.000000, -0.000000, 0.000000 }, 3.088758, 3.731382, 0.510000 );

    pEObj = instance.addEObj( "sgvf_w_lvd_b0094_1", 2001540, 4056793, 4036043, 4, { -163.598602f, 8.026373f, 214.030106f }, 0.991760f, 0.000048f, 0 );
    // States -> vf_line_on (mask: 1) vf_line_of (mask: 2)

    pEObj = instance.addEObj( "sgpl_s1d1_bosswall", 2001508, 4236989, 4036045, 4, { -303.983612f, 5.576412f, 276.214111f }, 1.000000f, 0.000000f, 0 );
    pEObj->addCollisionBox( { 0.014000, 2.500000, 0.000000 }, { 0.000000, -0.000000, 0.000000 }, 5.250000, 4.000000, 0.750000 );
    pEObj->addCollisionBox( { 44.942101, 1.970000, 0.000000 }, { 0.000000, -0.000000, 0.000000 }, 10.500000, 4.000000, 0.750000 );

    pEObj = instance.addEObj( "sgpl_s1d1_bossline", 2001509, 4236990, 4036046, 4, { -305.302002f, 5.542851f, 275.750885f }, 1.000000f, 0.000000f, 0 );

    pEObj = instance.addEObj( "sgbg_s1d1_m1_sht1", 2001506, 3653862, 4056797, 4, { -9.239832f, 24.789940f, 35.778252f }, 0.991760f, 0.000048f, 0 );
    // States -> open (mask: 1) close (mask: 2)
    pEObj->addCollisionBox( { 0.013983, 2.979504, 0.000000 }, { 0.000000, -0.000000, 0.000000 }, 3.088758, 3.731382, 0.510000 );

    pEObj = instance.addEObj( "sgvf_w_lvd_b0094", 2001507, 4035750, 4056798, 4, { -2.841087f, 23.114571f, 38.090420f }, 0.991760f, 0.000048f, 0 );
    // States -> vf_line_on (mask: 1) vf_line_of (mask: 2)

    pEObj = instance.addEObj( "Entrance", 2000182, 4096706, 4096707, 5, { 361.881714f, 46.092751f, -225.181305f }, 1.000000f, 0.000000f, 0 );
    // States -> vf_lock_on (mask: 1) vf_lock_of (mask: 2)
    pEObj->addCollisionBox( { 0.000000, 2.000000, -3.000000 }, { 0.000000, -0.000000, 0.000000 }, 1.300000, 4.000000, 0.250000 );
    pEObj->addCollisionBox( { 0.009802, 2.000000, 3.000000 }, { 0.000000, -0.000000, 0.000000 }, 1.300000, 4.000000, 0.250000 );
    pEObj->addCollisionBox( { 3.000000, 2.000000, 0.003891 }, { -0.000000, 1.570451, 0.000000 }, 1.300000, 4.000000, 0.250000 );
    pEObj->addCollisionBox( { -3.000000, 2.000000, 0.010976 }, { -0.000000, 1.570451, 0.000000 }, 1.300000, 4.000000, 0.250000 );
    pEObj->addCollisionBox( { -2.100000, 2.000000, -2.100000 }, { 0.000000, 0.785398, 0.000000 }, 1.400000, 4.000000, 0.250000 );
    pEObj->addCollisionBox( { 2.100000, 2.000000, 2.100000 }, { 0.000000, 0.785398, 0.000000 }, 1.400000, 4.000000, 0.250000 );
    pEObj->addCollisionBox( { 2.100000, 2.000000, -2.100000 }, { 0.000000, -0.785398, 0.000000 }, 1.400000, 4.000000, 0.250000 );
    pEObj->addCollisionBox( { -2.100000, 2.000000, 2.100000 }, { 0.000000, -0.785398, 0.000000 }, 1.400000, 4.000000, 0.250000 );

    pEObj = instance.addEObj( "Captainsquarterskey", 2000250, 0, 4192068, 4, { -100.625000f, 15.600010f, 137.150696f }, 1.000000f, 0.000000f, 0 );

    pEObj = instance.addEObj( "sgpl_s1d1_sghit_ctrl", 2000223, 4200832, 4200772, 4, { -24.018980f, 18.475060f, 111.404900f }, 1.000000f, 0.000000f, 0 );
    pEObj->addCollisionBox( { 0.000000, 0.000000, 0.000000 }, { 0.000000, 0.000000, 0.000000 }, 1.000000, 1.000000, 1.000000 );


    // set up encounters
    instance.registerEncounterDefinition( makeChopperEncounterDef(), instance.getAsInstanceContent() );
    instance.registerEncounterDefinition( makeMadisonEncounterDef(), instance.getAsInstanceContent() );
    instance.registerEncounterDefinition( makeMadison2EncounterDef(), instance.getAsInstanceContent() );
    instance.registerEncounterDefinition( makeDennEncounterDef(), instance.getAsInstanceContent() );
  }

  void onUpdate( InstanceContent& instance, uint64_t tickCount ) override
  {
    World::Encounter::EncounterPtr pEncounter = nullptr;
    auto encounterId = instance.getCustomVar( Variables::CurrEncounterId );

    switch( encounterId )
    {
      case ENCOUNTER_CHOPPER:
        pEncounter = instance.getEncounter( "Chopper" );
        break;
      case ENCOUNTER_RAMBADE:
        pEncounter = instance.getEncounter( "Madison" );
        break;
      case ENCOUNTER_RAMBADE_2:
        pEncounter = instance.getEncounter( "Madison2" );
        break;
      case ENCOUNTER_DENN:
        pEncounter = instance.getEncounter( "Denn" );
        break;
    }

    if( pEncounter )
    {
      pEncounter->update( tickCount );

      Entity::BNpcPtr pBNpc = nullptr;

      if( pEncounter->getId() == ENCOUNTER_CHOPPER )
        pBNpc = pEncounter->getBNpc( BOSS_CHOPPER );
      else if( pEncounter->getId() == ENCOUNTER_RAMBADE )
        pBNpc = pEncounter->getBNpc( BOSS_MADISON );
      else if( pEncounter->getId() == ENCOUNTER_RAMBADE_2 )
        pBNpc = pEncounter->getBNpc( BOSS_MADISON_2 );
      else if( pEncounter->getId() == ENCOUNTER_DENN )
        pBNpc = pEncounter->getBNpc( BOSS_DENN );

      if( pBNpc )
      {
        bool winConditionMet = false;

        if( pBNpc->getLayoutId() == BOSS_MADISON )
          winConditionMet = pBNpc->getHpPercent() < 50;
        else if( pBNpc->getLayoutId() == BOSS_MADISON_2 )
          winConditionMet = pBNpc->getHpPercent() < 5;
        else
          winConditionMet = !pBNpc->isAlive();

        // set the encounter to active if a player has aggro
        if( pBNpc->hateListGetHighest() && pEncounter->getStatus() == EncounterStatus::IDLE )
        {
          pEncounter->setStatus( EncounterStatus::ACTIVE );

          // todo: hacky workaround for undefined arena coords
          pEncounter->onEnterRange( pBNpc->hateListGetHighest() );
          pEncounter->onEnterRange( pBNpc );
        }
        // set the encounter as successful if boss is dead
        else if( winConditionMet && pEncounter->getStatus() != EncounterStatus::SUCCESS )
        {
          pEncounter->setStatus( EncounterStatus::SUCCESS );
        }
      }

      // all players dead probably, fail
      if( pBNpc && pEncounter->getStatus() == EncounterStatus::ACTIVE )
      {
        if( pBNpc->hateListGetHighest() == nullptr )
          pEncounter->setStatus( EncounterStatus::FAIL );
      }

      // todo: find a better place to put this?
      // todo: retail only spawns the encounter after passing the boss entrance/wall/line
      // enable the final encounter (probably make an onEnterRange and play this after event?)
      if( pEncounter->getId() == ENCOUNTER_RAMBADE_2 && pEncounter->getStatus() == EncounterStatus::SUCCESS && instance.getCustomVar( Variables::CurrEncounterId ) != ENCOUNTER_DENN )
      {
        instance.setCustomVar( Variables::CurrEncounterId, ENCOUNTER_DENN );
      }
    }
  }

  void onTalk( InstanceContent& instance, Entity::Player& player, Entity::EventObject& eobj, uint32_t eventId ) override
  {
    // bloody memo
    if( eobj.getName() == "Bloodymemo" )
    {
      eventMgr().playScene( player, eventId, 1, HIDE_HOTBAR, { 1 } );
    }
    // corals
    else if( eobj.getName() == "Bluecoralformation" || eobj.getName() == "Redcoralformation" || eobj.getName() == "Greencoralformation" )
    {
      eventMgr().playScene( player, eventId, 1, HIDE_HOTBAR, { 1 }, 
                            [ & ]( Entity::Player& player, const Event::SceneResult& result )
                            {
                              if( result.getResult( 0 ) == 0 )
                              {
                                eventMgr().eventActionStart( player, getId(), EventActionTouch,
                                                            [ & ]( Entity::Player& player, uint32_t eventId, uint64_t additional )
                                                            { 
                                                              eobj.setPermissionInvisibility( 1 );

                                                              if( eobj.getBaseId() == instance.getCustomVar( Coral ) )
                                                              {
                                                                instance.getEObjByName( "Inconspicuousswitch" )->setPermissionInvisibility( 0 );
                                                                instance.setVar( 0, Seq1 );
                                                                instance.sendEventLogMessage( player, instance, 2034, { 0, 0 } );

                                                                instance.getEObjByName( "Bluecoralformation" )->setPermissionInvisibility( 1 );
                                                                instance.getEObjByName( "Redcoralformation" )->setPermissionInvisibility( 1 );
                                                                instance.getEObjByName( "Greencoralformation" )->setPermissionInvisibility( 1 );
                                                              }
                                                              else
                                                              {
                                                                // TODO: spawn adds
                                                              }
                                                            },
                                                            nullptr, getId() );
                              }
                            } );
    }
    // Open the door and progress duty
    // spawn chopper
    else if( eobj.getName() == "Inconspicuousswitch" )
    {
      auto pEncounter = instance.getEncounter( "Chopper" );

      if( pEncounter->getStatus() == EncounterStatus::UNINITIALIZED )
        instance.setCustomVar( Variables::CurrEncounterId, ENCOUNTER_CHOPPER );
      else if( pEncounter->getStatus() == EncounterStatus::SUCCESS )
        eventMgr().eventActionStart( player, getId(), EventActionTouch, [ & ]( Entity::Player& player, uint32_t eventId, uint64_t additional ) {
                                      eobj.setPermissionInvisibility( 1 );

                                      auto pDoor = instance.getEObjByName( "Hiddendoor" );
                                      pDoor->setPermissionInvisibility( 7 );
                                      pDoor->setCollisionEnabled( false );

                                      instance.setVar( 0, Seq2 );
                                      instance.setCustomVar( Variables::CurrEncounterId, ENCOUNTER_RAMBADE );
                                      instance.sendEventLogMessage( player, instance, 2064, { 0, 0 } ); }, nullptr, getId() );
    }
    // Pick up key and progress duty
    else if( eobj.getName() == "Captainsquarterskey" )
    {
      eventMgr().eventActionStart( player, getId(), EventActionShort,
                                  [ & ]( Entity::Player& player, uint32_t eventId, uint64_t additional )
                                  {
                                    eobj.setPermissionInvisibility( 1 );
                                    instance.setVar( 0, Seq4 );
                                    instance.setCustomVar( Variables::CurrEncounterId, ENCOUNTER_RAMBADE_2 );
                                    instance.sendEventLogMessage( player, instance, 2031, { 2000512 } );
                                  },
                                  nullptr, getId() );
    }

    // Pick up 2nd key and set variable
    else if( eobj.getName() == "WaveriderGatekey" )
    {
      eventMgr().eventActionStart( player, getId(), EventActionShort,
                                  [ & ]( Entity::Player& player, uint32_t eventId, uint64_t additional )
                                  {
                                    eobj.setPermissionInvisibility( 1 );
                                    instance.setVar( 0, Seq5 );
                                    instance.sendEventLogMessage( player, instance, 2031, { 2000513 } );
                                  },
                                  nullptr, getId() );
    }

    // Open the door if the right key has been obtained
    else if( ( eobj.getName() == "Captainsquarters" && instance.getDirectorVar( 0 ) == Seq4 ) || 
        ( eobj.getName() == "WaveriderGate" && instance.getDirectorVar( 0 ) == Seq5 ) )
    {
      eventMgr().playScene( player, eventId, 1, HIDE_HOTBAR, { 1 }, 
                            [ & ]( Entity::Player& player, const Event::SceneResult& result )
                            {
                              if( result.getResult( 0 ) == 0 )
                              {
                                eventMgr().eventActionStart( player, getId(), EventActionTouch,
                                                      [ & ]( Entity::Player& player, uint32_t eventId, uint64_t additional )
                                                      {
                                                        eobj.setCollisionEnabled( false );
                                                        eobj.setPermissionInvisibility( 1 );
                                                        if( eobj.getName() == "Captainsquarters" )
                                                          instance.sendEventLogMessage( player, instance, 2059, { 668 } );
                                                        else
                                                          instance.sendEventLogMessage( player, instance, 2059, { 671 } );
                                                      },
                                                      nullptr, getId() );
                              }
                            } );
    }
    else if( eobj.getName() == "Shortcut" )
    {
      if( eobj.getPermissionInvisibility() == 0 )
      {
        eventMgr().playScene( player, eventId, 1, HIDE_HOTBAR, { 1 }, 
          [ & ]( Entity::Player& player, const Event::SceneResult& result )
          {
              if( result.getResult( 0 ) == 0 )
              {
                switch( instance.getCustomVar( Variables::CurrEncounterId ) )
                {
                  case ENCOUNTER_RAMBADE:
                  {
                    warpMgr().requestWarp( player, Common::WarpType::WARP_TYPE_INSTANCE_CONTENT, { POPRANGE_4033741[ 0 ], POPRANGE_4033741[ 1 ], POPRANGE_4033741[ 2 ] }, POPRANGE_4033741[ 3 ] );
                  }
                  break;
                  case ENCOUNTER_RAMBADE_2:
                  {
                    warpMgr().requestWarp( player, Common::WarpType::WARP_TYPE_INSTANCE_CONTENT, { POPRANGE_4033745[ 0 ], POPRANGE_4033745[ 1 ], POPRANGE_4033745[ 2 ] }, POPRANGE_4033745[ 3 ] );
                  }
                  break;
                  case ENCOUNTER_DENN:
                  {
                    warpMgr().requestWarp( player, Common::WarpType::WARP_TYPE_INSTANCE_CONTENT, { POPRANGE_4165184[ 0 ], POPRANGE_4165184[ 1 ], POPRANGE_4165184[ 2 ] }, POPRANGE_4165184[ 3 ] );
                  }
                  break;
                  default:
                    break;
                }
              }
          }
        );
      }
    }
    auto pEncounter = instance.getEncounter( "Denn" );
    if( pEncounter )
    {
      // todo: handle this all in TimelinePack
      const auto& name = eobj.getName();

      if( name != "Unnaturalripples" && name != "Unnaturalripples_1" && name != "Unnaturalripples_2" && name != "Unnaturalripples_3" )
        return;

      auto pTimeline = pEncounter->getTimelinePack();

      // handle ripples talk. only play the action if bubbling
      if( pTimeline->isPhaseActive( name, "Bubbles" ) )
      {
        eventMgr().eventActionStart( player, getId(), EventActionTouch, [ pTimeline, name ]( Entity::Player& player, uint32_t eventId, uint64_t additional ) {
          if( pTimeline->isPhaseActive( name, "Bubbles" ) )
            pTimeline->requestPhaseTransition( name, "Bubbles Interrupt" );
        }, nullptr, getId() );
      }
      // no bubbles
      else if( pTimeline->isPhaseActive( name, "Setup Phase" ) )
      {
        playerMgr().sendLogMessage( player, 2039 ); // There is nothing out of the ordinary.
      }
      
    }
  }

  void onEnterTerritory( InstanceContent& instance, Entity::Player& player, uint32_t eventId, uint16_t param1,
                         uint16_t param2 ) override
  {

  }

  void onCustomVarChange( InstanceContent& instance, uint32_t var, uint64_t val ) override
  {
    if( var == Variables::CurrEncounterId )
    {
      if( val == ENCOUNTER_CHOPPER )
      {
        instance.getEncounter( "Chopper" )->init();
      }
      else if( val == ENCOUNTER_RAMBADE )
      {
        instance.getEObjByName( "Shortcut" )->setPermissionInvisibility( 0 );
        instance.getEncounter( "Madison" )->init();
      }
      else if( val == ENCOUNTER_RAMBADE_2 )
      {
        instance.getEObjByName( "Shortcut" )->setPermissionInvisibility( 0 );
        instance.getEncounter( "Madison2" )->init();
      }
      else if( val == ENCOUNTER_DENN )
      {
        // todo: play cutscene 175
        instance.getEObjByName( "Shortcut" )->setPermissionInvisibility( 0 );
        instance.getEncounter( "Denn" )->init();
      }
    }
  }

  void onDirectorVarChange( InstanceContent& instance, uint8_t var, uint8_t val ) override
  {
    if( var == 0 && val == SeqFinish )
    {
      instance.sendDutyComplete();
    }
  }

  void onLeaveTerritory( InstanceContent& instance, Entity::Player& player ) override
  {
    if( instance.getDirectorVar( 0 ) != SeqFinish )
      return;

    if( auto quest = player.getQuest( 66211 ) )
    {
      if( quest->getSeq() == 3 )
      {
        quest->setSeq( 255 );
        player.updateQuest( quest.value() );
      }
    }
    else if( auto quest = player.getQuest( 65781 ) )
    {
      if( quest->getSeq() == 3 )
      {
        quest->setSeq( 255 );
        player.updateQuest( quest.value() );
      }
    }
  }

  void onEnterMapRange( InstanceContent& instance, Entity::Player& player, const MapRangeEntry& mapRange ) override
  {
    playerMgr().sendDebug( player, "Entered MapRange {}", mapRange.header.InstanceID );
  }

  void onExitMapRange( InstanceContent& instance, Entity::Player& player, const MapRangeEntry& mapRange ) override
  {
    playerMgr().sendDebug( player, "Exited MapRange {}", mapRange.header.InstanceID );
  }

  void onEnterEventRange( InstanceContent& instance, Entity::Player& player, const InstanceObjectCache::GimmickRect& gimmickRect ) override
  {
    // sastasha boss room layer instance object id
    if( gimmickRect.header.InstanceID == 4069552 && instance.getCustomVar( Variables::CurrEncounterId ) != ENCOUNTER_DENN )
    {
      uint32_t CUTSCENE_DENN = 175;
      auto pInstance = instance.getAsInstanceContent();
      for( const auto& [ id, pPlayer ] : instance.getPlayers() )
      {
        // dont queue an event if they already have one active
        if( pPlayer->hasCondition( Common::PlayerCondition::WatchingCutscene ) || pPlayer->hasCondition( Common::PlayerCondition::InNpcEvent ) )
          continue;

        eventMgr().eventStart( *pPlayer, pPlayer->getId(), instance.getDirectorId(), Event::EventHandler::GameProgress, 0, 0 );
        eventMgr().playScene( *pPlayer, instance.getDirectorId(), 3,
                              CONDITION_CUTSCENE,
                              { CUTSCENE_DENN, 1, 1 },
                              [ pInstance ]( Entity::Player& player, const Event::SceneResult& result ) {
                                if( pInstance && pInstance->getCustomVar( Variables::CurrEncounterId ) != ENCOUNTER_DENN )
                                {
                                  pInstance->setCustomVar( Variables::CurrEncounterId, ENCOUNTER_DENN );
                                }
                              } );
      }
    }
    playerMgr().sendDebug( player, "Entered EventRange {}", gimmickRect.header.InstanceID );
  }

  void onExitEventRange( InstanceContent& instance, Entity::Player& player, const InstanceObjectCache::GimmickRect& gimmickRect ) override
  {
    playerMgr().sendDebug( player, "Exited EventRange {}", gimmickRect.header.InstanceID );
  }
};

EXPOSE_SCRIPT( Sastasha );