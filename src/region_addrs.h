#pragma once
#include <cstdint>

// The menu DLL is shared by all three executables. Select the loaded title
// here rather than using the compile-time region of a guest hook.
namespace dwg2::addrs {
struct AchievementTables {
  uint32_t counts, pilots, missions, story_indices, story_flags, totals;
  uint32_t official, gallery, suits, records, metadata;
};
// Native eligibility checks at 82111AE0 (USA/EU) and 820E0DF8 (JP).
inline constexpr AchievementTables kWesternGoals{
    0x826FA288, 0x826FA2B8, 0x82702E28, 0x82696C70, 0x826FA190, 0x82739C20,
    0x8273DCE0, 0x8273EE58, 0x826FE2B8, 0x8270E5E8, 0x826FCAB8};
inline constexpr AchievementTables kJapaneseGoals{
    0x826AE4F4, 0x826D3030, 0x826DBBA0, 0x82615540, 0x8262CBF4, 0x82712998,
    0x827152F8, 0x82716418, 0x826D7030, 0x826E7360, 0x826D5830};
#if defined(DWG2_REGION_JP)
#define DWG2_SUB_CHECK_ACHIEVEMENTS sub_820E0DF8
inline constexpr auto& kCareerTables = kJapaneseGoals;
inline constexpr uint32_t kCareerTitle = 0x4E4D07FB, kInterimSlotType = 12;
inline constexpr unsigned kLocalAwardCount = 30;
#else
#define DWG2_SUB_CHECK_ACHIEVEMENTS sub_82111AE0
inline constexpr auto& kCareerTables = kWesternGoals;
inline constexpr uint32_t kCareerTitle = 0x4E4D0800, kInterimSlotType = 13;
// The final three Western awards require online Ace Points.
inline constexpr unsigned kLocalAwardCount = 27;
#endif
}  // namespace dwg2::addrs

#if defined(DWG2_REGION_JP)

// Hooked / imported guest function symbols (JP Gundam Musou 2, TitleID 4E4D07FB)
#define DWG2_SUB_CAMERA_PROJ sub_822C0F58
#define DWG2_IMP_CAMERA_PROJ __imp__sub_822C0F58
#define DWG2_SUB_CAMERA_REFRESH_A sub_820E9138
#define DWG2_IMP_CAMERA_REFRESH_A __imp__sub_820E9138
#define DWG2_SUB_CAMERA_REFRESH_B sub_822C0D90
#define DWG2_IMP_CAMERA_REFRESH_B __imp__sub_822C0D90
#define DWG2_SUB_SCENE_CAM_INPUT sub_82217490
#define DWG2_IMP_SCENE_CAM_INPUT __imp__sub_82217490
#define DWG2_SUB_SCENE_BOUNDS sub_8221BAC0
#define DWG2_IMP_SCENE_BOUNDS __imp__sub_8221BAC0
#define DWG2_SUB_VIS_MATRIX_INPUT sub_82214EC8
#define DWG2_IMP_VIS_MATRIX_INPUT __imp__sub_82214EC8
#define DWG2_SUB_FOV_TRIG_HALF sub_820F4858
#define DWG2_IMP_FOV_TRIG_HALF __imp__sub_820F4858
#define DWG2_SUB_FOV_TAN_HALF sub_82496890
#define DWG2_IMP_FOV_TAN_HALF __imp__sub_82496890
#define DWG2_SUB_FOV_FULL_ANGLE sub_822D18B0
#define DWG2_IMP_FOV_FULL_ANGLE __imp__sub_822D18B0
#define DWG2_SUB_CTRL_NINE_WAY sub_82128EF8
#define DWG2_SUB_SAVE_LOAD_CTRL sub_820E3288
#define DWG2_IMP_SAVE_LOAD_CTRL __imp__sub_820E3288
#define DWG2_IMP_SAVE_LOAD_ACTION __imp__sub_820E4678
#define DWG2_SUB_RESULTS_SAVE_PROMPT sub_8211B968
#define DWG2_IMP_RESULTS_SAVE_PROMPT __imp__sub_8211B968
#define DWG2_SUB_BOOT_INIT sub_821249F0
#define DWG2_SUB_BOOT_UPDATE sub_82124B88
#define DWG2_SUB_PC_STORAGE_TEXT sub_820FE570
#define DWG2_IMP_PC_STORAGE_TEXT __imp__sub_820FE570
#define DWG2_SUB_STARTUP_NOTICE sub_820E5D00
#define DWG2_IMP_STARTUP_NOTICE __imp__sub_820E5D00
#define DWG2_SUB_SAVE_WRITE_GUARD sub_820E6480
#define DWG2_IMP_SAVE_WRITE_GUARD __imp__sub_820E6480
#define DWG2_SUB_TITLE_UPDATE sub_82134880
#define DWG2_IMP_TITLE_UPDATE __imp__sub_82134880
#define DWG2_SUB_TITLE_DRAW sub_82134AF8
#define DWG2_IMP_TITLE_DRAW __imp__sub_82134AF8
#define DWG2_SUB_TITLE_EXIT sub_82134A20
#define DWG2_IMP_TITLE_EXIT __imp__sub_82134A20
#define DWG2_SUB_TITLE_CLEANUP sub_82134648
#define DWG2_IMP_TITLE_CLEANUP __imp__sub_82134648
#define DWG2_SUB_TITLE_ATTRACT sub_820F9198
#define DWG2_IMP_TITLE_ATTRACT __imp__sub_820F9198
#define DWG2_SUB_TITLE_SETUP sub_82134458
#define DWG2_IMP_TITLE_SETUP __imp__sub_82134458
#define DWG2_IMP_TITLE_DEV_CHECK __imp__sub_822BB560
#define DWG2_IMP_TITLE_DEV_FLUSH __imp__sub_822BB6F8
#define DWG2_IMP_WIDGET_INIT __imp__sub_8210BEC0
#define DWG2_IMP_WIDGET_DRAW __imp__sub_8210C1A8
#define DWG2_IMP_HEADING_DRAW __imp__sub_820FD808
#define DWG2_IMP_RECT_DRAW __imp__sub_820EB890
#define DWG2_IMP_RECT_COLOR __imp__sub_820F9680

#define DWG2_SUB_BATTLE_STEP sub_820E76A8
#define DWG2_IMP_BATTLE_STEP __imp__sub_820E76A8
#define DWG2_SUB_SCENE_TIME sub_82495CC0
#define DWG2_IMP_SCENE_TIME __imp__sub_82495CC0
#define DWG2_SUB_VIEW_UPLOAD sub_82216DF8
#define DWG2_IMP_VIEW_UPLOAD __imp__sub_82216DF8
#define DWG2_SUB_CAM_POSE sub_822C0E20
#define DWG2_IMP_CAM_POSE __imp__sub_822C0E20
#define DWG2_SUB_GUEST_SWAP sub_822B9780
#define DWG2_IMP_GUEST_SWAP __imp__sub_822B9780
#define DWG2_SUB_GPU_WAIT_SWAP sub_8229D668
#define DWG2_IMP_GPU_WAIT_SWAP __imp__sub_8229D668
#define DWG2_SUB_GPU_POLL sub_822A5A10
#define DWG2_IMP_GPU_POLL __imp__sub_822A5A10
#define DWG2_SUB_SWAP_QUEUE sub_8229D760
#define DWG2_IMP_SWAP_QUEUE __imp__sub_8229D760
#define DWG2_SUB_SWAP_CALLBACK sub_822A6070
#define DWG2_IMP_SWAP_CALLBACK __imp__sub_822A6070
#define DWG2_SUB_PARTICLE_FREE sub_8215F6C0
#define DWG2_IMP_PARTICLE_FREE __imp__sub_8215F6C0
#define DWG2_SUB_PARTICLE_RING sub_823137E8
#define DWG2_IMP_PARTICLE_RING __imp__sub_823137E8
#define DWG2_SUB_BATTLE_TICK sub_8211C390
#define DWG2_IMP_BATTLE_TICK __imp__sub_8211C390
#define DWG2_SUB_BATTLE_DRAW sub_8211D8D0
#define DWG2_IMP_BATTLE_DRAW __imp__sub_8211D8D0

#define DWG2_SUB_AFF_POS_A sub_8216A1E0
#define DWG2_IMP_AFF_POS_A __imp__sub_8216A1E0
#define DWG2_SUB_AFF_POS_B sub_8216A3C8
#define DWG2_IMP_AFF_POS_B __imp__sub_8216A3C8
#define DWG2_SUB_AFF_NEG sub_8216A5A8
#define DWG2_IMP_AFF_NEG __imp__sub_8216A5A8
#define DWG2_SUB_AFF_EOM sub_8216A758
#define DWG2_IMP_AFF_EOM __imp__sub_8216A758
#define DWG2_SUB_AFF_DRIFT sub_8216A8D0
#define DWG2_IMP_AFF_DRIFT __imp__sub_8216A8D0
#define DWG2_SUB_AFF_BATCH sub_82274FE8
#define DWG2_IMP_AFF_BATCH __imp__sub_82274FE8
#define DWG2_SUB_AFF_SCRIPT_ONE sub_8218EBA0
#define DWG2_IMP_AFF_SCRIPT_ONE __imp__sub_8218EBA0
#define DWG2_SUB_AFF_SCRIPT_ALL sub_8218FF88
#define DWG2_IMP_AFF_SCRIPT_ALL __imp__sub_8218FF88
#define DWG2_SUB_AFF_SCRIPT_PLAYABLE sub_821902B8
#define DWG2_IMP_AFF_SCRIPT_PLAYABLE __imp__sub_821902B8
#define DWG2_SUB_AFF_ACTIVE sub_821DB258
#define DWG2_IMP_AFF_ACTIVE __imp__sub_821DB258

namespace dwg2::addrs {
inline constexpr uint32_t kAddrPcStorageText = 0x820FE570u;
inline constexpr uint32_t kAddrTitleDraw = 0x82134AF8u;
inline constexpr uint32_t kAddrTitleUpdate = 0x82134880u;
inline constexpr uint32_t kAddrTitleExit = 0x82134A20u;
inline constexpr uint32_t kAddrTitleCleanup = 0x82134648u;
inline constexpr uint32_t kAddrRequiredPchFn = 0x8235B610u;
inline constexpr uint32_t kAddrCameraProj = 0x822C0F58u;
inline constexpr uint32_t kAddrCameraRefreshA = 0x820E9138u;
inline constexpr uint32_t kAddrCameraRefreshB = 0x822C0D90u;
inline constexpr uint32_t kAddrFovTrigHalf = 0x820F4858u;
inline constexpr uint32_t kAddrFovTanHalf = 0x82496890u;
inline constexpr uint32_t kAddrFovFullAngle = 0x822D18B0u;
inline constexpr uint32_t kAddrSceneCamInput = 0x82217490u;
inline constexpr uint32_t kAddrSceneBounds = 0x8221BAC0u;
inline constexpr uint32_t kAddrVisMatrixInput = 0x82214EC8u;
inline constexpr uint32_t kAddrCtrlNineWay = 0x82128EF8u;
inline constexpr uint32_t kAddrSaveLoadCtrl = 0x820E3288u;
inline constexpr uint32_t kAddrResultsSavePrompt = 0x8211B968u;
inline constexpr uint32_t kAddrBootInit = 0x821249F0u;
inline constexpr uint32_t kAddrBootUpdate = 0x82124B88u;

inline constexpr uint32_t kAddrBattleStep = 0x820E76A8u;
inline constexpr uint32_t kAddrSceneTime = 0x82495CC0u;
inline constexpr uint32_t kAddrViewUpload = 0x82216DF8u;
inline constexpr uint32_t kAddrCamPose = 0x822C0E20u;
inline constexpr uint32_t kAddrGuestSwap = 0x822B9780u;
inline constexpr uint32_t kAddrGpuWaitSwap = 0x8229D668u;
inline constexpr uint32_t kAddrGpuPoll = 0x822A5A10u;
inline constexpr uint32_t kAddrSwapQueue = 0x8229D760u;
inline constexpr uint32_t kAddrSwapCallback = 0x822A6070u;
inline constexpr uint32_t kAddrParticleFree = 0x8215F6C0u;
inline constexpr uint32_t kAddrParticleRing = 0x823137E8u;
inline constexpr uint32_t kAddrBattleTick = 0x8211C390u;
inline constexpr uint32_t kAddrBattleDraw = 0x8211D8D0u;

inline constexpr uint32_t kAddrAffPosA = 0x8216A1E0u;
inline constexpr uint32_t kAddrAffPosB = 0x8216A3C8u;
inline constexpr uint32_t kAddrAffNeg = 0x8216A5A8u;
inline constexpr uint32_t kAddrAffEom = 0x8216A758u;
inline constexpr uint32_t kAddrAffDrift = 0x8216A8D0u;
inline constexpr uint32_t kAddrAffBatch = 0x82274FE8u;
inline constexpr uint32_t kAddrAffScriptOne = 0x8218EBA0u;
inline constexpr uint32_t kAddrAffScriptAll = 0x8218FF88u;
inline constexpr uint32_t kAddrAffScriptPlayable = 0x821902B8u;
inline constexpr uint32_t kAddrAffActive = 0x821DB258u;

inline constexpr uint32_t kFovTrigCaller0 = 0x820F3CA4u;
inline constexpr uint32_t kFovTrigCaller1 = 0x82228B70u;
inline constexpr uint32_t kFovTrigCaller2 = 0x82314B14u;
inline constexpr uint32_t kFovTrigCaller3 = 0x82316D6Cu;
inline constexpr uint32_t kFovTanCaller0 = 0x823053E8u;
inline constexpr uint32_t kFovFullCaller0 = 0x822D337Cu;
inline constexpr uint32_t kFovFullCaller1 = 0x822D3520u;
inline constexpr uint32_t kFovFullCaller2 = 0x822D51FCu;
inline constexpr uint32_t kFovFullCaller3 = 0x822D5520u;
inline constexpr uint32_t kFovFullCaller4 = 0x822E4294u;

inline constexpr uint32_t kSceneTimeDeltaCaller = 0x820F71A0u;
inline constexpr uint32_t kSceneTimeScaleCaller = 0x820F71B4u;
inline constexpr uint32_t kBattleStepCaller = 0x820E03D8u;
inline constexpr uint32_t kViewUploadCallerA = 0x8211D640u;
inline constexpr uint32_t kViewUploadCallerB = 0x8211D7A8u;
inline constexpr uint32_t kGpuPollCaller = 0x8229D728u;
inline constexpr uint32_t kGuestSwapCaller = 0x820E03C8u;
inline constexpr uint32_t kSwapQueueCallerA = 0x822A636Cu;
inline constexpr uint32_t kSwapQueueCallerB = 0x822ACD80u;
inline constexpr uint32_t kCamPoseCaller = 0x82217590u;

inline constexpr uint32_t kStartupLoadCaller = 0x82134C74u;
inline constexpr uint32_t kAutoSaveOptionsCaller = 0x8212C000u;
inline constexpr uint32_t kMissionSaveCaller = 0x8226BBACu;
inline constexpr uint32_t kResultsSaveCaller = 0x8211BBB0u;
inline constexpr uint32_t kTitleAttractCaller = 0x821349E8u;

inline constexpr uint32_t kBootVtable = 0x820BD8ECu;
inline constexpr uint32_t kBattleSceneVtable = 0x820BD594u;
inline constexpr uint32_t kTitleOwnerVtable = 0x820BDD28u;
inline constexpr uint32_t kResultsSaveVtable = 0x820BD51Cu;

// .data globals (JP)
inline constexpr uint32_t kGameModeState = 0x826AE764u;
inline constexpr uint32_t kBootSplashState = 0x82600EACu;
inline constexpr uint32_t kBootSplashSubstate = 0x82600EB0u;
inline constexpr uint32_t kLoadingSubstate = 0x82602230u;
inline constexpr uint32_t kBattleFlags = 0x8288519Cu;
inline constexpr uint32_t kBattleRoot = 0x828851A0u;
inline constexpr uint32_t kBattlePlayer1 = 0x828851B0u;
inline constexpr uint32_t kParticleQueueManager = 0x826D17E0u;
inline constexpr uint32_t kBattleCameraData = 0x82885590u;
inline constexpr uint32_t kBattleManager = 0x826AE758u;
inline constexpr uint32_t kSaveWrittenBytes = 0x826AE37Cu;
inline constexpr uint32_t kSceneId = 0x826AE760u;
inline constexpr uint32_t kTitleInputMask = 0x826AE694u;
inline constexpr uint32_t kTitlePad0 = 0x826AE7B8u;
inline constexpr uint32_t kTitlePad1 = 0x826AE7B4u;
inline constexpr uint32_t kTitlePad2 = 0x826AE7FCu;
inline constexpr uint32_t kTitlePad3 = 0x826AE7F8u;
inline constexpr uint32_t kTitleFontStyleBase = 0x826B64C8u;
inline constexpr uint32_t kTitleFontStyle = 0x826D0CC8u;
inline constexpr uint32_t kTitleFontQueued0 = 0x826D0CE0u;
inline constexpr uint32_t kTitleFontQueued1 = 0x826D0CE1u;
inline constexpr uint32_t kTitleFontQueued2 = 0x826D0CEAu;
inline constexpr uint32_t kTitleFontQueued3 = 0x826D0CEBu;
inline constexpr uint32_t kTitleGraphicsDevice = 0x826AE640u;
inline constexpr uint32_t kPilotRecords = 0x826E7360u;
inline constexpr uint32_t kActivePilotCount = 0x826AE510u;
inline constexpr uint32_t kActiveWorkingStruct = 0x82713A38u;
inline constexpr uint32_t kActivePilotIndexStruct = 0x827139D8u;
}  // namespace dwg2::addrs

#elif defined(DWG2_REGION_EU)

// Hooked / imported guest function symbols (EU PAL, TitleID 4E4D0800)
#define DWG2_SUB_CAMERA_PROJ sub_82386938
#define DWG2_IMP_CAMERA_PROJ __imp__sub_82386938
#define DWG2_SUB_CAMERA_REFRESH_A sub_8211A0B8
#define DWG2_IMP_CAMERA_REFRESH_A __imp__sub_8211A0B8
#define DWG2_SUB_CAMERA_REFRESH_B sub_823862B0
#define DWG2_IMP_CAMERA_REFRESH_B __imp__sub_823862B0
#define DWG2_SUB_SCENE_CAM_INPUT sub_822257D0
#define DWG2_IMP_SCENE_CAM_INPUT __imp__sub_822257D0
#define DWG2_SUB_SCENE_BOUNDS sub_8222AC20
#define DWG2_IMP_SCENE_BOUNDS __imp__sub_8222AC20
#define DWG2_SUB_VIS_MATRIX_INPUT sub_82223790
#define DWG2_IMP_VIS_MATRIX_INPUT __imp__sub_82223790
#define DWG2_SUB_FOV_TRIG_HALF sub_82124360
#define DWG2_IMP_FOV_TRIG_HALF __imp__sub_82124360
#define DWG2_SUB_FOV_TAN_HALF sub_825487E8
#define DWG2_IMP_FOV_TAN_HALF __imp__sub_825487E8
#define DWG2_SUB_FOV_FULL_ANGLE sub_823A4448
#define DWG2_IMP_FOV_FULL_ANGLE __imp__sub_823A4448
#define DWG2_SUB_CTRL_NINE_WAY sub_8216AB10
#define DWG2_SUB_SAVE_LOAD_CTRL sub_82115D98
#define DWG2_IMP_SAVE_LOAD_CTRL __imp__sub_82115D98
#define DWG2_IMP_SAVE_LOAD_ACTION __imp__sub_82114688
#define DWG2_SUB_RESULTS_SAVE_PROMPT sub_82150480
#define DWG2_IMP_RESULTS_SAVE_PROMPT __imp__sub_82150480
#define DWG2_SUB_BOOT_INIT sub_821669A8
#define DWG2_SUB_BOOT_UPDATE sub_82166AE8
#define DWG2_SUB_BOOT_LANG sub_82118CB8
#define DWG2_IMP_BOOT_LANG __imp__sub_82118CB8
#define DWG2_SUB_PC_STORAGE_TEXT sub_82133F00
#define DWG2_IMP_PC_STORAGE_TEXT __imp__sub_82133F00
#define DWG2_SUB_STARTUP_NOTICE sub_82117220
#define DWG2_IMP_STARTUP_NOTICE __imp__sub_82117220
#define DWG2_SUB_SAVE_WRITE_GUARD sub_82117B20
#define DWG2_IMP_SAVE_WRITE_GUARD __imp__sub_82117B20
#define DWG2_SUB_TITLE_UPDATE sub_821771A8
#define DWG2_IMP_TITLE_UPDATE __imp__sub_821771A8
#define DWG2_SUB_TITLE_DRAW sub_82177248
#define DWG2_IMP_TITLE_DRAW __imp__sub_82177248
#define DWG2_SUB_TITLE_EXIT sub_821772B8
#define DWG2_IMP_TITLE_EXIT __imp__sub_821772B8
#define DWG2_SUB_TITLE_CLEANUP sub_82176908
#define DWG2_IMP_TITLE_CLEANUP __imp__sub_82176908
#define DWG2_SUB_TITLE_ATTRACT sub_82175240
#define DWG2_IMP_TITLE_ATTRACT __imp__sub_82175240
#define DWG2_SUB_TITLE_SETUP sub_821752E0
#define DWG2_IMP_TITLE_SETUP __imp__sub_821752E0
#define DWG2_IMP_TITLE_DEV_CHECK __imp__sub_82379B80
#define DWG2_IMP_TITLE_DEV_FLUSH __imp__sub_82379CF8
#define DWG2_IMP_WIDGET_INIT __imp__sub_8213EF30
#define DWG2_IMP_WIDGET_DRAW __imp__sub_82140960
#define DWG2_IMP_HEADING_DRAW __imp__sub_82130D70
#define DWG2_IMP_RECT_DRAW __imp__sub_8211A8C0
#define DWG2_IMP_RECT_COLOR __imp__sub_8212DB80

#define DWG2_SUB_BATTLE_STEP sub_82119218
#define DWG2_IMP_BATTLE_STEP __imp__sub_82119218
#define DWG2_SUB_SCENE_TIME sub_82546010
#define DWG2_IMP_SCENE_TIME __imp__sub_82546010
#define DWG2_SUB_VIEW_UPLOAD sub_82225318
#define DWG2_IMP_VIEW_UPLOAD __imp__sub_82225318
#define DWG2_SUB_CAM_POSE sub_82386340
#define DWG2_IMP_CAM_POSE __imp__sub_82386340
#define DWG2_SUB_GUEST_SWAP sub_82374810
#define DWG2_IMP_GUEST_SWAP __imp__sub_82374810
#define DWG2_SUB_GPU_WAIT_SWAP sub_822F9618
#define DWG2_IMP_GPU_WAIT_SWAP __imp__sub_822F9618
#define DWG2_SUB_GPU_POLL sub_823020E0
#define DWG2_IMP_GPU_POLL __imp__sub_823020E0
#define DWG2_SUB_SWAP_QUEUE sub_822F96E8
#define DWG2_IMP_SWAP_QUEUE __imp__sub_822F96E8
#define DWG2_SUB_SWAP_CALLBACK sub_82302930
#define DWG2_IMP_SWAP_CALLBACK __imp__sub_82302930
#define DWG2_SUB_PARTICLE_FREE sub_821A0450
#define DWG2_IMP_PARTICLE_FREE __imp__sub_821A0450
#define DWG2_SUB_PARTICLE_RING sub_823FAA88
#define DWG2_IMP_PARTICLE_RING __imp__sub_823FAA88
#define DWG2_SUB_BATTLE_TICK sub_82152518
#define DWG2_IMP_BATTLE_TICK __imp__sub_82152518
#define DWG2_SUB_BATTLE_DRAW sub_82152368
#define DWG2_IMP_BATTLE_DRAW __imp__sub_82152368

#define DWG2_SUB_AFF_POS_A sub_821ABEB8
#define DWG2_IMP_AFF_POS_A __imp__sub_821ABEB8
#define DWG2_SUB_AFF_POS_B sub_821AC098
#define DWG2_IMP_AFF_POS_B __imp__sub_821AC098
#define DWG2_SUB_AFF_NEG sub_821AC258
#define DWG2_IMP_AFF_NEG __imp__sub_821AC258
#define DWG2_SUB_AFF_EOM sub_821AC3F0
#define DWG2_IMP_AFF_EOM __imp__sub_821AC3F0
#define DWG2_SUB_AFF_DRIFT sub_821AC568
#define DWG2_IMP_AFF_DRIFT __imp__sub_821AC568
#define DWG2_SUB_AFF_BATCH sub_82286228
#define DWG2_IMP_AFF_BATCH __imp__sub_82286228
#define DWG2_SUB_AFF_SCRIPT_ONE sub_821CFB20
#define DWG2_IMP_AFF_SCRIPT_ONE __imp__sub_821CFB20
#define DWG2_SUB_AFF_SCRIPT_ALL sub_821D0610
#define DWG2_IMP_AFF_SCRIPT_ALL __imp__sub_821D0610
#define DWG2_SUB_AFF_SCRIPT_PLAYABLE sub_821D0828
#define DWG2_IMP_AFF_SCRIPT_PLAYABLE __imp__sub_821D0828
#define DWG2_SUB_AFF_ACTIVE sub_821E4018
#define DWG2_IMP_AFF_ACTIVE __imp__sub_821E4018

namespace dwg2::addrs {
inline constexpr uint32_t kAddrRequiredPchFn = 0x823EDBE8u;
inline constexpr uint32_t kAddrPcStorageText = 0x82133F00u;
inline constexpr uint32_t kAddrTitleDraw = 0x82177248u;
inline constexpr uint32_t kAddrTitleUpdate = 0x821771A8u;
inline constexpr uint32_t kAddrTitleExit = 0x821772B8u;
inline constexpr uint32_t kAddrTitleCleanup = 0x82176908u;
inline constexpr uint32_t kAddrCameraProj = 0x82386938u;
inline constexpr uint32_t kAddrCameraRefreshA = 0x8211A0B8u;
inline constexpr uint32_t kAddrCameraRefreshB = 0x823862B0u;
inline constexpr uint32_t kAddrFovTrigHalf = 0x82124360u;
inline constexpr uint32_t kAddrFovTanHalf = 0x825487E8u;
inline constexpr uint32_t kAddrFovFullAngle = 0x823A4448u;
inline constexpr uint32_t kAddrSceneCamInput = 0x822257D0u;
inline constexpr uint32_t kAddrSceneBounds = 0x8222AC20u;
inline constexpr uint32_t kAddrVisMatrixInput = 0x82223790u;
inline constexpr uint32_t kAddrCtrlNineWay = 0x8216AB10u;
inline constexpr uint32_t kAddrSaveLoadCtrl = 0x82115D98u;
inline constexpr uint32_t kAddrResultsSavePrompt = 0x82150480u;
inline constexpr uint32_t kAddrBootInit = 0x821669A8u;
inline constexpr uint32_t kAddrBootUpdate = 0x82166AE8u;
inline constexpr uint32_t kAddrBootLang = 0x82118CB8u;

inline constexpr uint32_t kAddrBattleStep = 0x82119218u;
inline constexpr uint32_t kAddrSceneTime = 0x82546010u;
inline constexpr uint32_t kAddrViewUpload = 0x82225318u;
inline constexpr uint32_t kAddrCamPose = 0x82386340u;
inline constexpr uint32_t kAddrGuestSwap = 0x82374810u;
inline constexpr uint32_t kAddrGpuWaitSwap = 0x822F9618u;
inline constexpr uint32_t kAddrGpuPoll = 0x823020E0u;
inline constexpr uint32_t kAddrSwapQueue = 0x822F96E8u;
inline constexpr uint32_t kAddrSwapCallback = 0x82302930u;
inline constexpr uint32_t kAddrParticleFree = 0x821A0450u;
inline constexpr uint32_t kAddrParticleRing = 0x823FAA88u;
inline constexpr uint32_t kAddrBattleTick = 0x82152518u;
inline constexpr uint32_t kAddrBattleDraw = 0x82152368u;

inline constexpr uint32_t kAddrAffPosA = 0x821ABEB8u;
inline constexpr uint32_t kAddrAffPosB = 0x821AC098u;
inline constexpr uint32_t kAddrAffNeg = 0x821AC258u;
inline constexpr uint32_t kAddrAffEom = 0x821AC3F0u;
inline constexpr uint32_t kAddrAffDrift = 0x821AC568u;
inline constexpr uint32_t kAddrAffBatch = 0x82286228u;
inline constexpr uint32_t kAddrAffScriptOne = 0x821CFB20u;
inline constexpr uint32_t kAddrAffScriptAll = 0x821D0610u;
inline constexpr uint32_t kAddrAffScriptPlayable = 0x821D0828u;
inline constexpr uint32_t kAddrAffActive = 0x821E4018u;

inline constexpr uint32_t kFovTrigCaller0 = 0x8240F270u;
inline constexpr uint32_t kFovTrigCaller1 = 0x8240FAA0u;
inline constexpr uint32_t kFovTrigCaller2 = 0x82410720u;
inline constexpr uint32_t kFovTrigCaller3 = 0x824122F0u;
inline constexpr uint32_t kFovTrigCaller4 = 0x82412064u;
inline constexpr uint32_t kFovTrigCaller5 = 0x824108C8u;
inline constexpr uint32_t kFovTrigCaller6 = 0x82410A24u;
inline constexpr uint32_t kFovTrigCaller7 = 0x82412258u;
inline constexpr uint32_t kFovTrigCaller8 = 0x82412528u;
inline constexpr uint32_t kFovTrigCaller9 = 0x82125D60u;
inline constexpr uint32_t kFovTanCaller0 = 0x823ECEBCu;
inline constexpr uint32_t kFovTanCaller1 = 0x823A4948u;
inline constexpr uint32_t kFovTanCaller2 = 0x823C8EF4u;
inline constexpr uint32_t kFovFullCaller0 = 0x823A4724u;

inline constexpr uint32_t kStartupLoadCaller = 0x82176AD0u;
inline constexpr uint32_t kAutoSaveOptionsCaller = 0x8216D2F0u;
inline constexpr uint32_t kMissionSaveCaller = 0x8227E62Cu;
inline constexpr uint32_t kResultsSaveCaller = 0x82150684u;
inline constexpr uint32_t kTitleAttractCaller = 0x8217720Cu;

inline constexpr uint32_t kSceneTimeDeltaCaller = 0x82128A50u;
inline constexpr uint32_t kSceneTimeScaleCaller = 0x82128A64u;
inline constexpr uint32_t kBattleStepCaller = 0x821107A8u;
inline constexpr uint32_t kViewUploadCallerA = 0x82151F38u;
inline constexpr uint32_t kViewUploadCallerB = 0x82152088u;
inline constexpr uint32_t kGpuPollCaller = 0x822F96B0u;
inline constexpr uint32_t kGuestSwapCaller = 0x82110798u;
inline constexpr uint32_t kSwapQueueCallerA = 0x82302C2Cu;
inline constexpr uint32_t kSwapQueueCallerB = 0x8230C960u;
inline constexpr uint32_t kCamPoseCaller = 0x822258C4u;

inline constexpr uint32_t kBootVtable = 0x82036DF4u;
inline constexpr uint32_t kBattleSceneVtable = 0x820361A4u;
inline constexpr uint32_t kTitleOwnerVtable = 0x82037480u;
inline constexpr uint32_t kResultsSaveVtable = 0x82035ED8u;
}  // namespace dwg2::addrs

#else

// Hooked / imported guest function symbols (USA, TitleID 4E4D0800)
#define DWG2_SUB_CAMERA_PROJ sub_82386940
#define DWG2_IMP_CAMERA_PROJ __imp__sub_82386940
#define DWG2_SUB_CAMERA_REFRESH_A sub_8211A220
#define DWG2_IMP_CAMERA_REFRESH_A __imp__sub_8211A220
#define DWG2_SUB_CAMERA_REFRESH_B sub_823862B8
#define DWG2_IMP_CAMERA_REFRESH_B __imp__sub_823862B8
#define DWG2_SUB_SCENE_CAM_INPUT sub_82225750
#define DWG2_IMP_SCENE_CAM_INPUT __imp__sub_82225750
#define DWG2_SUB_SCENE_BOUNDS sub_8222ADB8
#define DWG2_IMP_SCENE_BOUNDS __imp__sub_8222ADB8
#define DWG2_SUB_VIS_MATRIX_INPUT sub_82223710
#define DWG2_IMP_VIS_MATRIX_INPUT __imp__sub_82223710
#define DWG2_SUB_FOV_TRIG_HALF sub_821244B8
#define DWG2_IMP_FOV_TRIG_HALF __imp__sub_821244B8
#define DWG2_SUB_FOV_TAN_HALF sub_82548738
#define DWG2_IMP_FOV_TAN_HALF __imp__sub_82548738
#define DWG2_SUB_FOV_FULL_ANGLE sub_823A44E8
#define DWG2_IMP_FOV_FULL_ANGLE __imp__sub_823A44E8
#define DWG2_SUB_CTRL_NINE_WAY sub_8216AB80
#define DWG2_SUB_SAVE_LOAD_CTRL sub_82115E08
#define DWG2_IMP_SAVE_LOAD_CTRL __imp__sub_82115E08
#define DWG2_IMP_SAVE_LOAD_ACTION __imp__sub_82114688
#define DWG2_SUB_RESULTS_SAVE_PROMPT sub_821505D8
#define DWG2_IMP_RESULTS_SAVE_PROMPT __imp__sub_821505D8
#define DWG2_SUB_BOOT_INIT sub_821669F8
#define DWG2_SUB_BOOT_UPDATE sub_82166B38
#define DWG2_SUB_BOOT_LANG sub_82118C80
#define DWG2_IMP_BOOT_LANG __imp__sub_82118C80
#define DWG2_SUB_PC_STORAGE_TEXT sub_82133FC0
#define DWG2_IMP_PC_STORAGE_TEXT __imp__sub_82133FC0
#define DWG2_SUB_STARTUP_NOTICE sub_82117290
#define DWG2_IMP_STARTUP_NOTICE __imp__sub_82117290
#define DWG2_SUB_SAVE_WRITE_GUARD sub_82117B90
#define DWG2_IMP_SAVE_WRITE_GUARD __imp__sub_82117B90
#define DWG2_SUB_TITLE_UPDATE sub_821771D8
#define DWG2_IMP_TITLE_UPDATE __imp__sub_821771D8
#define DWG2_SUB_TITLE_DRAW sub_82177278
#define DWG2_IMP_TITLE_DRAW __imp__sub_82177278
#define DWG2_SUB_TITLE_EXIT sub_821772E8
#define DWG2_IMP_TITLE_EXIT __imp__sub_821772E8
#define DWG2_SUB_TITLE_CLEANUP sub_82176938
#define DWG2_IMP_TITLE_CLEANUP __imp__sub_82176938
#define DWG2_SUB_TITLE_ATTRACT sub_82175270
#define DWG2_IMP_TITLE_ATTRACT __imp__sub_82175270
#define DWG2_SUB_TITLE_SETUP sub_82175310
#define DWG2_IMP_TITLE_SETUP __imp__sub_82175310
#define DWG2_IMP_TITLE_DEV_CHECK __imp__sub_82379BB8
#define DWG2_IMP_TITLE_DEV_FLUSH __imp__sub_82379D30
#define DWG2_IMP_WIDGET_INIT __imp__sub_8213EF88
#define DWG2_IMP_WIDGET_DRAW __imp__sub_821409B8
#define DWG2_IMP_HEADING_DRAW __imp__sub_82130E30
#define DWG2_IMP_RECT_DRAW __imp__sub_8211AA28
#define DWG2_IMP_RECT_COLOR __imp__sub_8212DC40

#define DWG2_SUB_BATTLE_STEP sub_82119380
#define DWG2_IMP_BATTLE_STEP __imp__sub_82119380
#define DWG2_SUB_SCENE_TIME sub_82545F60
#define DWG2_IMP_SCENE_TIME __imp__sub_82545F60
#define DWG2_SUB_VIEW_UPLOAD sub_82225298
#define DWG2_IMP_VIEW_UPLOAD __imp__sub_82225298
#define DWG2_SUB_CAM_POSE sub_82386348
#define DWG2_IMP_CAM_POSE __imp__sub_82386348
#define DWG2_SUB_GUEST_SWAP sub_82374848
#define DWG2_IMP_GUEST_SWAP __imp__sub_82374848
#define DWG2_SUB_GPU_WAIT_SWAP sub_822F9680
#define DWG2_IMP_GPU_WAIT_SWAP __imp__sub_822F9680
#define DWG2_SUB_GPU_POLL sub_82302148
#define DWG2_IMP_GPU_POLL __imp__sub_82302148
#define DWG2_SUB_SWAP_QUEUE sub_822F9750
#define DWG2_IMP_SWAP_QUEUE __imp__sub_822F9750
#define DWG2_SUB_SWAP_CALLBACK sub_82302998
#define DWG2_IMP_SWAP_CALLBACK __imp__sub_82302998
#define DWG2_SUB_PARTICLE_FREE sub_821A0578
#define DWG2_IMP_PARTICLE_FREE __imp__sub_821A0578
#define DWG2_SUB_PARTICLE_RING sub_823FAC30
#define DWG2_IMP_PARTICLE_RING __imp__sub_823FAC30
#define DWG2_SUB_BATTLE_TICK sub_82152670
#define DWG2_IMP_BATTLE_TICK __imp__sub_82152670
#define DWG2_SUB_BATTLE_DRAW sub_821524C0
#define DWG2_IMP_BATTLE_DRAW __imp__sub_821524C0

#define DWG2_SUB_AFF_POS_A sub_821ABF98
#define DWG2_IMP_AFF_POS_A __imp__sub_821ABF98
#define DWG2_SUB_AFF_POS_B sub_821AC178
#define DWG2_IMP_AFF_POS_B __imp__sub_821AC178
#define DWG2_SUB_AFF_NEG sub_821AC338
#define DWG2_IMP_AFF_NEG __imp__sub_821AC338
#define DWG2_SUB_AFF_EOM sub_821AC4D0
#define DWG2_IMP_AFF_EOM __imp__sub_821AC4D0
#define DWG2_SUB_AFF_DRIFT sub_821AC648
#define DWG2_IMP_AFF_DRIFT __imp__sub_821AC648
#define DWG2_SUB_AFF_BATCH sub_822862C8
#define DWG2_IMP_AFF_BATCH __imp__sub_822862C8
#define DWG2_SUB_AFF_SCRIPT_ONE sub_821CFD78
#define DWG2_IMP_AFF_SCRIPT_ONE __imp__sub_821CFD78
#define DWG2_SUB_AFF_SCRIPT_ALL sub_821D0868
#define DWG2_IMP_AFF_SCRIPT_ALL __imp__sub_821D0868
#define DWG2_SUB_AFF_SCRIPT_PLAYABLE sub_821D0A80
#define DWG2_IMP_AFF_SCRIPT_PLAYABLE __imp__sub_821D0A80
#define DWG2_SUB_AFF_ACTIVE sub_821E4220
#define DWG2_IMP_AFF_ACTIVE __imp__sub_821E4220

namespace dwg2::addrs {
inline constexpr uint32_t kAddrRequiredPchFn = 0x823EDD90u;
inline constexpr uint32_t kAddrPcStorageText = 0x82133FC0u;
inline constexpr uint32_t kAddrTitleDraw = 0x82177278u;
inline constexpr uint32_t kAddrTitleUpdate = 0x821771D8u;
inline constexpr uint32_t kAddrTitleExit = 0x821772E8u;
inline constexpr uint32_t kAddrTitleCleanup = 0x82176938u;
inline constexpr uint32_t kAddrCameraProj = 0x82386940u;
inline constexpr uint32_t kAddrCameraRefreshA = 0x8211A220u;
inline constexpr uint32_t kAddrCameraRefreshB = 0x823862B8u;
inline constexpr uint32_t kAddrFovTrigHalf = 0x821244B8u;
inline constexpr uint32_t kAddrFovTanHalf = 0x82548738u;
inline constexpr uint32_t kAddrFovFullAngle = 0x823A44E8u;
inline constexpr uint32_t kAddrSceneCamInput = 0x82225750u;
inline constexpr uint32_t kAddrSceneBounds = 0x8222ADB8u;
inline constexpr uint32_t kAddrVisMatrixInput = 0x82223710u;
inline constexpr uint32_t kAddrCtrlNineWay = 0x8216AB80u;
inline constexpr uint32_t kAddrSaveLoadCtrl = 0x82115E08u;
inline constexpr uint32_t kAddrResultsSavePrompt = 0x821505D8u;
inline constexpr uint32_t kAddrBootInit = 0x821669F8u;
inline constexpr uint32_t kAddrBootUpdate = 0x82166B38u;
inline constexpr uint32_t kAddrBootLang = 0x82118C80u;

inline constexpr uint32_t kAddrBattleStep = 0x82119380u;
inline constexpr uint32_t kAddrSceneTime = 0x82545F60u;
inline constexpr uint32_t kAddrViewUpload = 0x82225298u;
inline constexpr uint32_t kAddrCamPose = 0x82386348u;
inline constexpr uint32_t kAddrGuestSwap = 0x82374848u;
inline constexpr uint32_t kAddrGpuWaitSwap = 0x822F9680u;
inline constexpr uint32_t kAddrGpuPoll = 0x82302148u;
inline constexpr uint32_t kAddrSwapQueue = 0x822F9750u;
inline constexpr uint32_t kAddrSwapCallback = 0x82302998u;
inline constexpr uint32_t kAddrParticleFree = 0x821A0578u;
inline constexpr uint32_t kAddrParticleRing = 0x823FAC30u;
inline constexpr uint32_t kAddrBattleTick = 0x82152670u;
inline constexpr uint32_t kAddrBattleDraw = 0x821524C0u;

inline constexpr uint32_t kAddrAffPosA = 0x821ABF98u;
inline constexpr uint32_t kAddrAffPosB = 0x821AC178u;
inline constexpr uint32_t kAddrAffNeg = 0x821AC338u;
inline constexpr uint32_t kAddrAffEom = 0x821AC4D0u;
inline constexpr uint32_t kAddrAffDrift = 0x821AC648u;
inline constexpr uint32_t kAddrAffBatch = 0x822862C8u;
inline constexpr uint32_t kAddrAffScriptOne = 0x821CFD78u;
inline constexpr uint32_t kAddrAffScriptAll = 0x821D0868u;
inline constexpr uint32_t kAddrAffScriptPlayable = 0x821D0A80u;
inline constexpr uint32_t kAddrAffActive = 0x821E4220u;

inline constexpr uint32_t kFovTrigCaller0 = 0x8240F378u;
inline constexpr uint32_t kFovTrigCaller1 = 0x8240FBA8u;
inline constexpr uint32_t kFovTrigCaller2 = 0x82410828u;
inline constexpr uint32_t kFovTrigCaller3 = 0x824123F8u;
inline constexpr uint32_t kFovTrigCaller4 = 0x8241216Cu;
inline constexpr uint32_t kFovTrigCaller5 = 0x824109D0u;
inline constexpr uint32_t kFovTrigCaller6 = 0x82410B2Cu;
inline constexpr uint32_t kFovTrigCaller7 = 0x82412360u;
inline constexpr uint32_t kFovTrigCaller8 = 0x82412630u;
inline constexpr uint32_t kFovTrigCaller9 = 0x82125E70u;
inline constexpr uint32_t kFovTanCaller0 = 0x823ED064u;
inline constexpr uint32_t kFovTanCaller1 = 0x823A4A18u;
inline constexpr uint32_t kFovTanCaller2 = 0x823C90CCu;
inline constexpr uint32_t kFovFullCaller0 = 0x823A47F4u;

inline constexpr uint32_t kStartupLoadCaller = 0x82176B00u;
inline constexpr uint32_t kAutoSaveOptionsCaller = 0x8216D360u;
inline constexpr uint32_t kMissionSaveCaller = 0x8227E76Cu;
inline constexpr uint32_t kResultsSaveCaller = 0x821507DCu;
inline constexpr uint32_t kTitleAttractCaller = 0x8217723Cu;

inline constexpr uint32_t kSceneTimeDeltaCaller = 0x82128B00u;
inline constexpr uint32_t kSceneTimeScaleCaller = 0x82128B14u;
inline constexpr uint32_t kBattleStepCaller = 0x821107A8u;
inline constexpr uint32_t kViewUploadCallerA = 0x82152090u;
inline constexpr uint32_t kViewUploadCallerB = 0x821521E0u;
inline constexpr uint32_t kGpuPollCaller = 0x822F9718u;
inline constexpr uint32_t kGuestSwapCaller = 0x82110798u;
inline constexpr uint32_t kSwapQueueCallerA = 0x82302C94u;
inline constexpr uint32_t kSwapQueueCallerB = 0x8230C9C8u;
inline constexpr uint32_t kCamPoseCaller = 0x82225844u;

inline constexpr uint32_t kBootVtable = 0x82036DE4u;
inline constexpr uint32_t kBattleSceneVtable = 0x82036194u;
inline constexpr uint32_t kTitleOwnerVtable = 0x82037480u;
inline constexpr uint32_t kResultsSaveVtable = 0x82035EC8u;
}  // namespace dwg2::addrs

#endif

#if !defined(DWG2_REGION_JP)
namespace dwg2::addrs {
// .data globals (identical +0 offset across USA and EU)
inline constexpr uint32_t kBootGameLang = 0x826C3B14u;
inline constexpr uint32_t kGameModeState = 0x826C39A4u;
inline constexpr uint32_t kBootSplashState = 0x8269FCA0u;
inline constexpr uint32_t kBootSplashSubstate = 0x8269FCA4u;
inline constexpr uint32_t kLoadingSubstate = 0x82698D54u;
inline constexpr uint32_t kBattleFlags = 0x826CB400u;
inline constexpr uint32_t kBattleRoot = 0x826C4F00u;
inline constexpr uint32_t kBattlePlayer1 = 0x826C4F10u;
inline constexpr uint32_t kParticleQueueManager = 0x826F77A0u;
inline constexpr uint32_t kBattleCameraData = 0x826C52F0u;
inline constexpr uint32_t kBattleManager = 0x826C3998u;
inline constexpr uint32_t kSaveWrittenBytes = 0x826C362Cu;
inline constexpr uint32_t kSceneId = 0x826C39A0u;
inline constexpr uint32_t kTitleInputMask = 0x826DAE90u;
inline constexpr uint32_t kTitlePad0 = 0x826C39F8u;
inline constexpr uint32_t kTitlePad1 = 0x826C39F4u;
inline constexpr uint32_t kTitlePad2 = 0x826C3A3Cu;
inline constexpr uint32_t kTitlePad3 = 0x826C3A38u;
inline constexpr uint32_t kTitleFontStyleBase = 0x826DAEB0u;
inline constexpr uint32_t kTitleFontStyle = 0x826F56B0u;
inline constexpr uint32_t kTitleFontQueued0 = 0x826F56C8u;
inline constexpr uint32_t kTitleFontQueued1 = 0x826F56C9u;
inline constexpr uint32_t kTitleFontQueued2 = 0x826F56D2u;
inline constexpr uint32_t kTitleFontQueued3 = 0x826F56D3u;
inline constexpr uint32_t kTitleGraphicsDevice = 0x8295F510u;
inline constexpr uint32_t kPilotRecords = 0x8270E5E8u;
inline constexpr uint32_t kActivePilotCount = 0x826FA2A4u;
inline constexpr uint32_t kActiveWorkingStruct = 0x8273ACC0u;
inline constexpr uint32_t kActivePilotIndexStruct = 0x8273AC60u;
}  // namespace dwg2::addrs
#endif
