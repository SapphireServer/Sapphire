#include <ScriptObject.h>
#include <Territory/InstanceContent.h>
#include <Actor/EventObject.h>

using namespace Sapphire;

class TheAetherochemicalResearchFacility : public Sapphire::ScriptAPI::InstanceContentScript
{
public:
  TheAetherochemicalResearchFacility() : Sapphire::ScriptAPI::InstanceContentScript( 38 )
  {}


  // Triad Control
  static constexpr float POPRANGE_6259016[ 4 ] = { 230.016693f, -457.054596f, 91.818268f, -0.016975f };

  // Material Distribution
  static constexpr float POPRANGE_5783034[ 4 ] = { -48.095928f, 201.125793f, 55.576889f, -0.000000f };

  // Security Passage
  static constexpr float POPRANGE_5783090[ 4 ] = { 312.799988f, 222.199997f, 272.242889f, 1.570451f };

  // Triad Control
  static constexpr float POPRANGE_5934851[ 4 ] = { 226.515594f, -88.860260f, 66.639923f, -0.000000f };

  // Material Transport
  static constexpr float POPRANGE_5783711[ 4 ] = { -48.047150f, 391.675507f, -252.527100f, -0.000000f };

  // Material Distribution
  static constexpr float POPRANGE_5783721[ 4 ] = { -48.094398f, 201.125793f, 55.579231f, -0.000000f };

  // Autolift
  static constexpr float POPRANGE_5784107[ 4 ] = { 317.382111f, 222.204407f, 271.736603f, -1.570451f };

  // Triad Control
  static constexpr float POPRANGE_5786700[ 4 ] = { 226.772507f, -90.137543f, 55.052429f, -0.000000f };

  // Neurolink
  static constexpr float POPRANGE_5786704[ 4 ] = { 234.219193f, -96.339432f, -145.893906f, -0.000000f };

  // Autolift
  static constexpr float POPRANGE_5906048[ 4 ] = { 308.762390f, -27.922791f, 275.773285f, -0.523599f };

  // Autolift
  static constexpr float POPRANGE_5888746[ 4 ] = { -360.989105f, -299.983887f, -249.929993f, 1.570451f };

  // Autolift
  static constexpr float POPRANGE_5888748[ 4 ] = { -361.033112f, -299.984009f, -251.877899f, 0.523599f };

  // Triad Control
  static constexpr float POPRANGE_5858703[ 4 ] = { 230.114899f, -456.323608f, 96.856163f, -0.000000f };

  // Triad Control
  static constexpr float POPRANGE_5937913[ 4 ] = { 234.260406f, -456.350891f, 113.806198f, 3.141593f };


  //
  // Instance State
  //
  void onInit( InstanceContent& instance ) override
  {
    Entity::EventObjectPtr pEObj;

    pEObj = instance.addEObj( "Entrance", 2000182, 5782651, 5783009, 5, { -332.999207f, 400.000000f, -297.435211f }, 1.000000f, 0.000000f, 0 );
    pEObj->addCollisionBox( { 0.000000, 2.000000, -3.000000 }, { 0.000000, -0.000000, 0.000000 }, 1.300000, 4.000000, 0.250000 );
    pEObj->addCollisionBox( { 0.009802, 2.000000, 3.000000 }, { 0.000000, -0.000000, 0.000000 }, 1.300000, 4.000000, 0.250000 );
    pEObj->addCollisionBox( { 3.000000, 2.000000, 0.003891 }, { -0.000000, 1.570451, 0.000000 }, 1.300000, 4.000000, 0.250000 );
    pEObj->addCollisionBox( { -3.000000, 2.000000, 0.010976 }, { -0.000000, 1.570451, 0.000000 }, 1.300000, 4.000000, 0.250000 );
    pEObj->addCollisionBox( { -2.100000, 2.000000, -2.100000 }, { 0.000000, 0.785398, 0.000000 }, 1.400000, 4.000000, 0.250000 );
    pEObj->addCollisionBox( { 2.100000, 2.000000, 2.100000 }, { 0.000000, 0.785398, 0.000000 }, 1.400000, 4.000000, 0.250000 );
    pEObj->addCollisionBox( { 2.100000, 2.000000, -2.100000 }, { 0.000000, -0.785398, 0.000000 }, 1.400000, 4.000000, 0.250000 );
    pEObj->addCollisionBox( { -2.100000, 2.000000, 2.100000 }, { 0.000000, -0.785398, 0.000000 }, 1.400000, 4.000000, 0.250000 );

    pEObj = instance.addEObj( "Shortcut", 2000700, 0, 5783028, 4, { -309.444885f, 400.000000f, -287.942108f }, 0.991760f, 0.000048f, 0 );

    pEObj = instance.addEObj( "sgbg_a2d1_b1_cata1", 2005295, 5698524, 5785890, 4, { -232.841797f, 402.044098f, -353.718689f }, 1.000000f, 0.000000f, 0 );
    // States -> catapult_hide_a (mask: 1) catapult_hide_a (mask: 2) catapult_show_a (mask: 4) catapult_show_b (mask: 8) catapult_hide_b (mask: 16) catapult_hide_c (mask: 32)
    pEObj->addCollisionBox( { 0.164197, 7.719820, 0.087249 }, { 0.000000, -0.000000, 0.000000 }, 12.455900, 8.144122, 2.003951 );

    pEObj = instance.addEObj( "sgbg_a2d1_b1_cata1_1", 2005296, 5698521, 5785891, 4, { -177.212006f, 398.044098f, -361.393311f }, 1.000000f, 0.000000f, 0 );
    // States -> catapult_hide_a (mask: 1) catapult_hide_a (mask: 2) catapult_show_a (mask: 4) catapult_show_b (mask: 8) catapult_hide_b (mask: 16) catapult_hide_c (mask: 32)
    pEObj->addCollisionBox( { 0.164197, 7.719820, 0.087249 }, { 0.000000, -0.000000, 0.000000 }, 12.455900, 8.144122, 2.003951 );

    pEObj = instance.addEObj( "sgbg_a2d1_b1_cata3", 2005297, 5698523, 5785892, 4, { -162.152802f, 398.044098f, -369.069885f }, 1.000000f, 0.000000f, 0 );
    // States -> catapult3_hide_a (mask: 1) catapult3_hide_a (mask: 2) catapult3_show_a (mask: 4) catapult3_show_b (mask: 8) catapult3_hide_b (mask: 16) catapult3_hide_c (mask: 32)
    pEObj->addCollisionBox( { 0.164197, 7.719820, 0.087249 }, { 0.000000, -0.000000, 0.000000 }, 12.455900, 8.144122, 2.003951 );

    pEObj = instance.addEObj( "sgbg_a2d1_b1_cata3_1", 2005298, 5698522, 5785893, 4, { -176.852295f, 398.044098f, -382.745087f }, 1.000000f, 0.000000f, 0 );
    // States -> catapult3_hide_a (mask: 1) catapult3_hide_a (mask: 2) catapult3_show_a (mask: 4) catapult3_show_b (mask: 8) catapult3_hide_b (mask: 16) catapult3_hide_c (mask: 32)
    pEObj->addCollisionBox( { 0.164197, 7.719820, 0.087249 }, { 0.000000, -0.000000, 0.000000 }, 12.455900, 8.144122, 2.003951 );

    pEObj = instance.addEObj( "sgbg_a2d1_b1_garek", 2005299, 5886628, 5786223, 4, { -168.304993f, 394.044098f, -296.534088f }, 1.000000f, 0.000000f, 0 );
    // States -> wreckage_show_a (mask: 1) wreckage_show_a (mask: 2) wreckage_hide_a (mask: 4) wreckage_hide_b (mask: 8)
    pEObj->addCollisionBox( { 0.000000, 2.533248, 0.000000 }, { 0.000000, -0.000000, 0.000000 }, 8.022142, 3.236665, 2.323275 );

    pEObj = instance.addEObj( "sgbg_a2d1_b2_conto", 2005300, 5686456, 5786224, 4, { 28.763180f, 209.979401f, 211.474701f }, 0.991760f, 0.000048f, 0 );
    // States -> system_live_a (mask: 1) system_live_a (mask: 2) system_break_a (mask: 4) system_break_b (mask: 8)
    pEObj->addCollisionCylinder( { 0.000000, 0.100000, 0.000000 }, 1.000000, 0.300000 );

    pEObj = instance.addEObj( "sgbg_a2d1_b2_conto_1", 2005301, 5686457, 5786226, 4, { 100.159401f, 220.000000f, 272.267090f }, 1.000000f, 0.000000f, 0 );
    // States -> system_live_a (mask: 1) system_live_a (mask: 2) system_break_a (mask: 4) system_break_b (mask: 8)
    pEObj->addCollisionCylinder( { 0.000000, 0.100000, 0.000000 }, 1.000000, 0.300000 );

    pEObj = instance.addEObj( "sgvf_w_lvd_b0094", 2002735, 0, 5786706, 4, { -133.497498f, 394.924286f, -295.299713f }, 1.400000f, -1.570451f, 0 );

    pEObj = instance.addEObj( "sgpl_w_lvd_b0118_col_char", 2002872, 5786705, 5786707, 4, { -140.602203f, 394.529388f, -295.997314f }, 1.000000f, 0.000000f, 0 );
    pEObj->addCollisionBox( { 0.000000, 5.843446, 0.000000 }, { 0.000000, -0.000000, 0.000000 }, 7.500000, 7.343446, 0.750000 );

    pEObj = instance.addEObj( "sgvf_w_lvd_b0094_1", 2002735, 0, 5786712, 4, { 228.611694f, 225.066895f, 272.124695f }, 1.400000f, -1.570451f, 0 );

    pEObj = instance.addEObj( "sgpl_w_lvd_b0118_col_char_1", 2002872, 5786711, 5786713, 4, { 220.192200f, 224.639603f, 271.691895f }, 1.000000f, 0.000000f, 0 );
    pEObj->addCollisionBox( { 0.000000, 5.843446, 0.000000 }, { 0.000000, -0.000000, 0.000000 }, 7.500000, 7.343446, 0.750000 );

    pEObj = instance.addEObj( "sgpl_w_lvd_b0118_col_char_2", 2002872, 5786715, 5786717, 4, { 265.170685f, 225.066895f, 271.760712f }, 1.000000f, 0.000000f, 0 );
    pEObj->addCollisionBox( { 0.000000, 5.843446, 0.000000 }, { 0.000000, -0.000000, 0.000000 }, 7.500000, 7.343446, 0.750000 );

    pEObj = instance.addEObj( "sgvf_w_lvd_b0094_2", 2002735, 0, 5786725, 4, { 230.175598f, -96.457947f, -160.689804f }, 1.400000f, 0.000000f, 0 );

    pEObj = instance.addEObj( "sgpl_w_lvd_b0118_col_char_3", 2002872, 5786724, 5786726, 4, { 231.302200f, -96.512383f, -143.853394f }, 1.000000f, 0.000000f, 0 );
    pEObj->addCollisionBox( { 0.000000, 5.843446, 0.000000 }, { 0.000000, -0.000000, 0.000000 }, 7.500000, 7.343446, 0.750000 );

    pEObj = instance.addEObj( "sgbg_a2d1_b1_door1", 2005310, 5698551, 5787154, 4, { -81.047653f, 394.430786f, -296.243713f }, 0.991760f, 0.000048f, 0 );
    // States -> Bridge_hide_a (mask: 1) Bridge_hide_a (mask: 2) Bridge_show_a (mask: 4) Bridge_show_b (mask: 8)
    pEObj->addCollisionBox( { 0.000000, 10.662820, 16.494980 }, { 0.000000, -0.000000, 0.000000 }, 7.201718, 11.021710, 0.661865 );

    pEObj = instance.addEObj( "Exit", 2000139, 0, 5858705, 4, { 230.936203f, -456.457886f, 65.952606f }, 1.000000f, 0.000000f, 0 );

    pEObj = instance.addEObj( "sgvf_w_lvd_b0094_3", 2002735, 0, 5859270, 4, { 229.505203f, -456.329193f, 99.828033f }, 1.000000f, 0.000000f, 0 );

    pEObj = instance.addEObj( "sgpl_w_lvd_b0118_col_char_4", 2002872, 5859273, 5859276, 4, { 229.632996f, -456.457886f, 93.179420f }, 1.000000f, 0.000000f, 0 );
    pEObj->addCollisionBox( { 0.000000, 5.843446, 0.000000 }, { 0.000000, -0.000000, 0.000000 }, 7.500000, 7.343446, 0.750000 );

    pEObj = instance.addEObj( "Liftterminal", 2005308, 0, 5861191, 4, { 203.525803f, -28.163019f, 195.849503f }, 0.991760f, -1.570451f, 0 );

    pEObj = instance.addEObj( "Liftterminal_1", 2005309, 0, 5861279, 4, { 229.755005f, -59.269020f, 94.956909f }, 0.991760f, -1.570451f, 0 );

    pEObj = instance.addEObj( "sgbg_a2d1_b0_sfaft", 2005306, 5815811, 5888686, 4, { -359.609406f, -299.984009f, -249.805496f }, 0.991760f, 0.000048f, 0 );
    // States -> shaft_def (mask: 1) shaft_def (mask: 2) shaft_down (mask: 4) shaft_down_anim (mask: 8) shaft_end (mask: 16) shaft_end_anim (mask: 32)
    pEObj->addCollisionBox( { -8.787218, 3.225233, 0.616142 }, { 0.000000, -0.000000, 0.000000 }, 0.574425, 5.541337, 5.574924 );
    pEObj->addCollisionBox( { -3.462724, 3.225233, -8.160791 }, { 0.000000, -1.047197, 0.000000 }, 0.574425, 5.541337, 5.858641 );

    pEObj = instance.addEObj( "Liftterminal_2", 2005307, 0, 5888695, 4, { -351.717102f, -299.983887f, -250.003098f }, 0.991760f, -1.570451f, 0 );

    pEObj = instance.addEObj( "sgvf_a2d1_b0686", 2005293, 5889119, 5888777, 4, { 28.122299f, 209.979401f, 220.050293f }, 1.000000f, 0.000000f, 0 );
    // States -> wavevfx_off (mask: 1) wavevfx_on (mask: 2)

    pEObj = instance.addEObj( "sgvf_a2d1_b0686_1", 2005294, 5889137, 5888778, 4, { 111.924896f, 219.958694f, 271.931000f }, 1.000000f, 0.000000f, 0 );
    // States -> wavevfx_off (mask: 1) wavevfx_on (mask: 2)

    pEObj = instance.addEObj( "sgbg_a2d1_b1_cata2", 2006038, 5891863, 5901002, 4, { -103.765701f, 394.988708f, -312.957214f }, 1.000000f, 0.000000f, 0 );
    // States -> catapult2_show (mask: 1) catapult2_show (mask: 2) catapult2_hide_b (mask: 4) catapult2_hide_c (mask: 8)

    pEObj = instance.addEObj( "sgbg_a2d1_b1_cata2_1", 2006039, 5891860, 5901003, 4, { -102.201103f, 394.988708f, -278.118988f }, 1.000000f, 0.000000f, 0 );
    // States -> catapult2_show (mask: 1) catapult2_show (mask: 2) catapult2_hide_b (mask: 4) catapult2_hide_c (mask: 8)

    pEObj = instance.addEObj( "sgbg_a2d1_b3_boss1", 2006040, 5855034, 5901005, 4, { 230.235901f, -96.457947f, -181.102600f }, 1.000000f, 0.000000f, 0 );
    // States -> base_def (mask: 1) base_anim_a (mask: 2) base_anim_b (mask: 4) base_ice_anim (mask: 8)

    pEObj = instance.addEObj( "sgvf_w_btl_b0923", 2007168, 0, 6265765, 4, { 248.035400f, 225.116302f, 271.869995f }, 0.991760f, 0.000048f, 0 );

    pEObj = instance.addEObj( "sgbg_w_qic_002_01a", 2007177, 6268147, 6275961, 4, { 230.075500f, -456.357605f, 58.431438f }, 1.000000f, 0.000000f, 0 );
    // States -> ma_off (mask: 1) ma_on2off (mask: 2) ma_on (mask: 4) ma_off2on (mask: 8) ma_eff (mask: 16) ma_on2eff (mask: 32)

    pEObj = instance.addEObj( "sgvf_a2d1_b0940", 2007178, 6275911, 6275973, 4, { 230.467407f, -456.457886f, 79.306190f }, 1.000000f, 0.000000f, 0 );
    // States -> fire_off (mask: 1) fire_on (mask: 2) fire_on2 (mask: 4)
  }

  void onReset( InstanceContent& instance ) override
  {
  }

  void onUpdate( InstanceContent& instance, uint64_t tickCount ) override
  {
  }

  void onStateChange( InstanceContent& instance, InstanceContentState oldState, InstanceContentState newState ) override
  {
  }

  //
  // onTalk
  //
  void onTalk( InstanceContent& instance, Entity::Player& player, Entity::EventObject& eobj, uint32_t eventId ) override
  {
  }

  void onTalk( InstanceContent& instance, Entity::Player& player, uint32_t eventId, uint64_t actorId ) override
  {
  }

  //
  // Teri / Position handling
  //
  void onEnterTerritory( InstanceContent& instance, Entity::Player& player, uint32_t eventId, uint16_t param1, uint16_t param2 ) override
  {
  }

  void onLeaveTerritory( InstanceContent& instance, Entity::Player& player ) override
  {
  }

  void onEnterMapRange( InstanceContent& instance, Entity::Player& player, const MapRangeEntry& mapRange ) override
  {
  }

  void onExitMapRange( InstanceContent& instance, Entity::Player& player, const MapRangeEntry& mapRange ) override
  {
  }

  void onEnterEventRange( InstanceContent& instance, Entity::Player& player, const InstanceObjectCache::GimmickRect& gimmickRect ) override
  {
  }

  void onExitEventRange( InstanceContent& instance, Entity::Player& player, const InstanceObjectCache::GimmickRect& gimmickRect ) override
  {
  }

  //
  // Director and Custom Vars
  //
  void onDirectorSeqChange( InstanceContent& instance, uint8_t seq ) override
  {
  }

  void onDirectorFlagChange( InstanceContent& instance, uint8_t flag ) override
  {
  }

  void onDirectorVarChange( InstanceContent& instance, uint8_t var, uint8_t val ) override
  {
  }

  void onCustomVarChange( InstanceContent& instance, uint32_t var, uint64_t val ) override
  {
  }

  //
  // Actor Events
  //
  void onActorDeath( InstanceContent& instance, Entity::Chara& chara ) override
  {
  }
};

EXPOSE_SCRIPT( TheAetherochemicalResearchFacility );