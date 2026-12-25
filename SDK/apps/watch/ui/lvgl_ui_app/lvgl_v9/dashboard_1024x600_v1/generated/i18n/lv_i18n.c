#include "./lv_i18n.h"

#define UNUSED(x) (void)(x)

static inline uint32_t op_n(int32_t val) { return (uint32_t)(val < 0 ? -val : val); }
static inline uint32_t op_i(uint32_t val) { return val; }
// always zero, when decimal part not exists.
static inline uint32_t op_v(uint32_t val) { UNUSED(val); return 0;}
static inline uint32_t op_w(uint32_t val) { UNUSED(val); return 0; }
static inline uint32_t op_f(uint32_t val) { UNUSED(val); return 0; }
static inline uint32_t op_t(uint32_t val) { UNUSED(val); return 0; }


#define I18N_MODE_COMFORT_ID 1
#define I18N_ODO_TOTAL_ID 2
#define I18N_TRIP_CURRENT_ID 3
#define I18N_NAV_ARRIVE_DEMO_ID 4
#define I18N_NAV_ROAD_DEMO_ID 5
#define I18N_TIP_UPGRADING_ID 6
#define I18N_TIP_UPGRADE_OK_ID 7
#define I18N_TIP_UPGRADE_FAIL_ID 8
#define I18N_NAV_PROMPT_NONE_ID 9
#define I18N_NAV_PROMPT_STRAIGHT_ID 10
#define I18N_NAV_PROMPT_LEFT_ID 11
#define I18N_NAV_PROMPT_RIGHT_ID 12
#define I18N_NAV_PROMPT_SLIGHT_LEFT_ID 13
#define I18N_NAV_PROMPT_SLIGHT_RIGHT_ID 14
#define I18N_NAV_PROMPT_SHARP_LEFT_ID 15
#define I18N_NAV_PROMPT_SHARP_RIGHT_ID 16
#define I18N_NAV_PROMPT_U_TURN_ID 17
#define I18N_NAV_PROMPT_ARRIVAL_ID 18
#define I18N_NAV_PROMPT_OFF_ROUTE_ID 19
#define I18N_NAV_PROMPT_UNKNOWN_ID 20
#define I18N_NAV_UNIT_KM_ID 21
#define I18N_NAV_UNIT_M_ID 22
#define I18N_NAV_LEFT_FMT_ID 23
#define I18N_CAMERA_REC_PREVIEW_ID 24
#define I18N_CAMERA_REC_PLAYBACK_ID 25

#define I18N_LV_FONT_MISANS_MEDIUM_36_ID 1
#define I18N_LV_FONT_MISANS_MEDIUM_31_ID 2
#define I18N_LV_FONT_MISANS_MEDIUM_26_ID 3
#define I18N_LV_FONT_MISANS_MEDIUM_34_ID 4
#define I18N_LV_FONT_MISANS_MEDIUM_32_ID 5
#define I18N_LV_FONT_FANGSONG_36_ID 6
#define I18N_LV_FONT_FANGSONG_31_ID 7
#define I18N_LV_FONT_FANGSONG_26_ID 8
#define I18N_LV_FONT_FANGSONG_34_ID 9
#define I18N_LV_FONT_FANGSONG_32_ID 10
#define I18N_LV_FONT_MALGUNGOTHIC_32_ID 11
#define I18N_LV_FONT_FANGSONG_30_ID 12

typedef struct {
  const char * msg_name;
  uint16_t msg_id;
} msg_mapping_t;

typedef struct {
  const lv_font_t * font_ptr;
  uint16_t font_id;
} font_mapping_t;

static const msg_mapping_t msg_mapping[] = {
  {"MODE_COMFORT", I18N_MODE_COMFORT_ID},
  {"ODO_TOTAL", I18N_ODO_TOTAL_ID},
  {"TRIP_CURRENT", I18N_TRIP_CURRENT_ID},
  {"NAV_ARRIVE_DEMO", I18N_NAV_ARRIVE_DEMO_ID},
  {"NAV_ROAD_DEMO", I18N_NAV_ROAD_DEMO_ID},
  {"TIP_UPGRADING", I18N_TIP_UPGRADING_ID},
  {"TIP_UPGRADE_OK", I18N_TIP_UPGRADE_OK_ID},
  {"TIP_UPGRADE_FAIL", I18N_TIP_UPGRADE_FAIL_ID},
  {"NAV_PROMPT_NONE", I18N_NAV_PROMPT_NONE_ID},
  {"NAV_PROMPT_STRAIGHT", I18N_NAV_PROMPT_STRAIGHT_ID},
  {"NAV_PROMPT_LEFT", I18N_NAV_PROMPT_LEFT_ID},
  {"NAV_PROMPT_RIGHT", I18N_NAV_PROMPT_RIGHT_ID},
  {"NAV_PROMPT_SLIGHT_LEFT", I18N_NAV_PROMPT_SLIGHT_LEFT_ID},
  {"NAV_PROMPT_SLIGHT_RIGHT", I18N_NAV_PROMPT_SLIGHT_RIGHT_ID},
  {"NAV_PROMPT_SHARP_LEFT", I18N_NAV_PROMPT_SHARP_LEFT_ID},
  {"NAV_PROMPT_SHARP_RIGHT", I18N_NAV_PROMPT_SHARP_RIGHT_ID},
  {"NAV_PROMPT_U_TURN", I18N_NAV_PROMPT_U_TURN_ID},
  {"NAV_PROMPT_ARRIVAL", I18N_NAV_PROMPT_ARRIVAL_ID},
  {"NAV_PROMPT_OFF_ROUTE", I18N_NAV_PROMPT_OFF_ROUTE_ID},
  {"NAV_PROMPT_UNKNOWN", I18N_NAV_PROMPT_UNKNOWN_ID},
  {"NAV_UNIT_KM", I18N_NAV_UNIT_KM_ID},
  {"NAV_UNIT_M", I18N_NAV_UNIT_M_ID},
  {"NAV_LEFT_FMT", I18N_NAV_LEFT_FMT_ID},
  {"CAMERA_REC_PREVIEW", I18N_CAMERA_REC_PREVIEW_ID},
  {"CAMERA_REC_PLAYBACK", I18N_CAMERA_REC_PLAYBACK_ID},
  {NULL, 0} // End mark
};

static const font_mapping_t font_mapping[] = {
  {&lv_font_MiSans_Medium_36, I18N_LV_FONT_MISANS_MEDIUM_36_ID},
  {&lv_font_MiSans_Medium_31, I18N_LV_FONT_MISANS_MEDIUM_31_ID},
  {&lv_font_MiSans_Medium_26, I18N_LV_FONT_MISANS_MEDIUM_26_ID},
  {&lv_font_MiSans_Medium_34, I18N_LV_FONT_MISANS_MEDIUM_34_ID},
  {&lv_font_MiSans_Medium_32, I18N_LV_FONT_MISANS_MEDIUM_32_ID},
  {&lv_font_fangsong_36, I18N_LV_FONT_FANGSONG_36_ID},
  {&lv_font_fangsong_31, I18N_LV_FONT_FANGSONG_31_ID},
  {&lv_font_fangsong_26, I18N_LV_FONT_FANGSONG_26_ID},
  {&lv_font_fangsong_34, I18N_LV_FONT_FANGSONG_34_ID},
  {&lv_font_fangsong_32, I18N_LV_FONT_FANGSONG_32_ID},
  {&lv_font_malgungothic_32, I18N_LV_FONT_MALGUNGOTHIC_32_ID},
  {&lv_font_fangsong_30, I18N_LV_FONT_FANGSONG_30_ID},
  {NULL, 0} // End mark
};

static const lv_i18n_phrase_t zh_cn_singulars[] = {
  { I18N_MODE_COMFORT_ID, I18N_LV_FONT_MISANS_MEDIUM_36_ID, "舒适模式" },
  { I18N_ODO_TOTAL_ID, I18N_LV_FONT_MISANS_MEDIUM_31_ID, "累计" },
  { I18N_TRIP_CURRENT_ID, I18N_LV_FONT_MISANS_MEDIUM_31_ID, "本次" },
  { I18N_NAV_ARRIVE_DEMO_ID, I18N_LV_FONT_MISANS_MEDIUM_26_ID, "9:50到达" },
  { I18N_NAV_ROAD_DEMO_ID, I18N_LV_FONT_MISANS_MEDIUM_34_ID, "深南大道" },
  { I18N_TIP_UPGRADING_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "正在升级，请勿断电" },
  { I18N_TIP_UPGRADE_OK_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "升级成功！" },
  { I18N_TIP_UPGRADE_FAIL_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "升级失败" },
  { I18N_NAV_PROMPT_NONE_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "无提示" },
  { I18N_NAV_PROMPT_STRAIGHT_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "直行" },
  { I18N_NAV_PROMPT_LEFT_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "左转" },
  { I18N_NAV_PROMPT_RIGHT_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "右转" },
  { I18N_NAV_PROMPT_SLIGHT_LEFT_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "稍左转" },
  { I18N_NAV_PROMPT_SLIGHT_RIGHT_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "稍右转" },
  { I18N_NAV_PROMPT_SHARP_LEFT_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "左急转" },
  { I18N_NAV_PROMPT_SHARP_RIGHT_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "右急转" },
  { I18N_NAV_PROMPT_U_TURN_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "掉头" },
  { I18N_NAV_PROMPT_ARRIVAL_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "到达" },
  { I18N_NAV_PROMPT_OFF_ROUTE_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "偏离路线" },
  { I18N_NAV_PROMPT_UNKNOWN_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "未知提示" },
  { I18N_NAV_UNIT_KM_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "千米后" },
  { I18N_NAV_UNIT_M_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "米后" },
  { I18N_NAV_LEFT_FMT_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "剩余%dm" },
  { I18N_CAMERA_REC_PREVIEW_ID, I18N_LV_FONT_FANGSONG_30_ID, "预览" },
  { I18N_CAMERA_REC_PLAYBACK_ID, I18N_LV_FONT_FANGSONG_30_ID, "回放" },
  { 0, 0, NULL }
};

static const lv_i18n_phrase_t zh_cn_plurals_other[] = {

  { 0, 0, NULL }
};

static uint8_t zh_cn_plural_fn(int32_t num)
{
  uint32_t n = op_n(num); UNUSED(n);
  uint32_t i = op_i(n); UNUSED(i);
  uint32_t v = op_v(n); UNUSED(v);

  if ((i == 1 && v == 0)) return LV_I18N_PLURAL_TYPE_ONE;
  return LV_I18N_PLURAL_TYPE_OTHER;
}

static const lv_i18n_lang_t zh_cn_lang = {
  .locale_name = "zh_cn",
  .singulars = zh_cn_singulars,
  .plurals[LV_I18N_PLURAL_TYPE_OTHER] = zh_cn_plurals_other,
  .locale_plural_fn = zh_cn_plural_fn
};
static const lv_i18n_phrase_t en_singulars[] = {
  { I18N_MODE_COMFORT_ID, I18N_LV_FONT_MISANS_MEDIUM_36_ID, "Comfort" },
  { I18N_ODO_TOTAL_ID, I18N_LV_FONT_MISANS_MEDIUM_31_ID, "Total" },
  { I18N_TRIP_CURRENT_ID, I18N_LV_FONT_MISANS_MEDIUM_31_ID, "Trip" },
  { I18N_NAV_ARRIVE_DEMO_ID, I18N_LV_FONT_MISANS_MEDIUM_26_ID, "Arrive 9:50" },
  { I18N_NAV_ROAD_DEMO_ID, I18N_LV_FONT_MISANS_MEDIUM_34_ID, "Shennan Blvd" },
  { I18N_TIP_UPGRADING_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "Updating, do not power off" },
  { I18N_TIP_UPGRADE_OK_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "Update done!" },
  { I18N_TIP_UPGRADE_FAIL_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "Update failed" },
  { I18N_NAV_PROMPT_NONE_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "No prompt" },
  { I18N_NAV_PROMPT_STRAIGHT_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "Straight" },
  { I18N_NAV_PROMPT_LEFT_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "Turn left" },
  { I18N_NAV_PROMPT_RIGHT_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "Turn right" },
  { I18N_NAV_PROMPT_SLIGHT_LEFT_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "Slight left" },
  { I18N_NAV_PROMPT_SLIGHT_RIGHT_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "Slight right" },
  { I18N_NAV_PROMPT_SHARP_LEFT_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "Sharp left" },
  { I18N_NAV_PROMPT_SHARP_RIGHT_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "Sharp right" },
  { I18N_NAV_PROMPT_U_TURN_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "U-turn" },
  { I18N_NAV_PROMPT_ARRIVAL_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "Arrive" },
  { I18N_NAV_PROMPT_OFF_ROUTE_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "Off route" },
  { I18N_NAV_PROMPT_UNKNOWN_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "Unknown" },
  { I18N_NAV_UNIT_KM_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "km later" },
  { I18N_NAV_UNIT_M_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "m later" },
  { I18N_NAV_LEFT_FMT_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "Remaining %dm" },
  { I18N_CAMERA_REC_PREVIEW_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "Preview" },
  { I18N_CAMERA_REC_PLAYBACK_ID, I18N_LV_FONT_MISANS_MEDIUM_32_ID, "Playback" },
  { 0, 0, NULL }
};

static const lv_i18n_phrase_t en_plurals_other[] = {

  { 0, 0, NULL }
};

static uint8_t en_plural_fn(int32_t num)
{
  uint32_t n = op_n(num); UNUSED(n);
  uint32_t i = op_i(n); UNUSED(i);
  uint32_t v = op_v(n); UNUSED(v);

  if ((i == 1 && v == 0)) return LV_I18N_PLURAL_TYPE_ONE;
  return LV_I18N_PLURAL_TYPE_OTHER;
}

static const lv_i18n_lang_t en_lang = {
  .locale_name = "en",
  .singulars = en_singulars,
  .plurals[LV_I18N_PLURAL_TYPE_OTHER] = en_plurals_other,
  .locale_plural_fn = en_plural_fn
};
static const lv_i18n_phrase_t ja_singulars[] = {
  { I18N_MODE_COMFORT_ID, I18N_LV_FONT_FANGSONG_36_ID, "コンフォートモード" },
  { I18N_ODO_TOTAL_ID, I18N_LV_FONT_FANGSONG_31_ID, "累計" },
  { I18N_TRIP_CURRENT_ID, I18N_LV_FONT_FANGSONG_31_ID, "今回" },
  { I18N_NAV_ARRIVE_DEMO_ID, I18N_LV_FONT_FANGSONG_26_ID, "9:50到着" },
  { I18N_NAV_ROAD_DEMO_ID, I18N_LV_FONT_FANGSONG_34_ID, "深南大通り" },
  { I18N_TIP_UPGRADING_ID, I18N_LV_FONT_FANGSONG_32_ID, "アップグレード中、電源を切らないでください" },
  { I18N_TIP_UPGRADE_OK_ID, I18N_LV_FONT_FANGSONG_32_ID, "アップグレード成功！" },
  { I18N_TIP_UPGRADE_FAIL_ID, I18N_LV_FONT_FANGSONG_32_ID, "アップグレード失敗" },
  { I18N_NAV_PROMPT_NONE_ID, I18N_LV_FONT_FANGSONG_32_ID, "案内なし" },
  { I18N_NAV_PROMPT_STRAIGHT_ID, I18N_LV_FONT_FANGSONG_32_ID, "直進" },
  { I18N_NAV_PROMPT_LEFT_ID, I18N_LV_FONT_FANGSONG_32_ID, "左折" },
  { I18N_NAV_PROMPT_RIGHT_ID, I18N_LV_FONT_FANGSONG_32_ID, "右折" },
  { I18N_NAV_PROMPT_SLIGHT_LEFT_ID, I18N_LV_FONT_FANGSONG_32_ID, "やや左折" },
  { I18N_NAV_PROMPT_SLIGHT_RIGHT_ID, I18N_LV_FONT_FANGSONG_32_ID, "やや右折" },
  { I18N_NAV_PROMPT_SHARP_LEFT_ID, I18N_LV_FONT_FANGSONG_32_ID, "急左折" },
  { I18N_NAV_PROMPT_SHARP_RIGHT_ID, I18N_LV_FONT_FANGSONG_32_ID, "急右折" },
  { I18N_NAV_PROMPT_U_TURN_ID, I18N_LV_FONT_FANGSONG_32_ID, "Uターン" },
  { I18N_NAV_PROMPT_ARRIVAL_ID, I18N_LV_FONT_FANGSONG_32_ID, "到着" },
  { I18N_NAV_PROMPT_OFF_ROUTE_ID, I18N_LV_FONT_FANGSONG_32_ID, "ルートを外れました" },
  { I18N_NAV_PROMPT_UNKNOWN_ID, I18N_LV_FONT_FANGSONG_32_ID, "不明な案内" },
  { I18N_NAV_UNIT_KM_ID, I18N_LV_FONT_FANGSONG_32_ID, "km後" },
  { I18N_NAV_UNIT_M_ID, I18N_LV_FONT_FANGSONG_32_ID, "m後" },
  { I18N_NAV_LEFT_FMT_ID, I18N_LV_FONT_FANGSONG_32_ID, "残り%dm" },
  { I18N_CAMERA_REC_PREVIEW_ID, I18N_LV_FONT_FANGSONG_32_ID, "プレビュー" },
  { I18N_CAMERA_REC_PLAYBACK_ID, I18N_LV_FONT_FANGSONG_32_ID, "再生" },
  { 0, 0, NULL }
};

static const lv_i18n_phrase_t ja_plurals_other[] = {

  { 0, 0, NULL }
};

static uint8_t ja_plural_fn(int32_t num)
{
  uint32_t n = op_n(num); UNUSED(n);
  uint32_t i = op_i(n); UNUSED(i);
  uint32_t v = op_v(n); UNUSED(v);

  if ((i == 1 && v == 0)) return LV_I18N_PLURAL_TYPE_ONE;
  return LV_I18N_PLURAL_TYPE_OTHER;
}

static const lv_i18n_lang_t ja_lang = {
  .locale_name = "ja",
  .singulars = ja_singulars,
  .plurals[LV_I18N_PLURAL_TYPE_OTHER] = ja_plurals_other,
  .locale_plural_fn = ja_plural_fn
};
static const lv_i18n_phrase_t ko_singulars[] = {
  { I18N_MODE_COMFORT_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "편안 모드" },
  { I18N_ODO_TOTAL_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "누적" },
  { I18N_TRIP_CURRENT_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "이번" },
  { I18N_NAV_ARRIVE_DEMO_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "9:50 도착" },
  { I18N_NAV_ROAD_DEMO_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "선난대로" },
  { I18N_TIP_UPGRADING_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "업그레이드 중, 전원을 끄지 마세요" },
  { I18N_TIP_UPGRADE_OK_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "업그레이드 성공!" },
  { I18N_TIP_UPGRADE_FAIL_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "업그레이드 실패" },
  { I18N_NAV_PROMPT_NONE_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "안내 없음" },
  { I18N_NAV_PROMPT_STRAIGHT_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "직진" },
  { I18N_NAV_PROMPT_LEFT_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "좌회전" },
  { I18N_NAV_PROMPT_RIGHT_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "우회전" },
  { I18N_NAV_PROMPT_SLIGHT_LEFT_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "약간 좌회전" },
  { I18N_NAV_PROMPT_SLIGHT_RIGHT_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "약간 우회전" },
  { I18N_NAV_PROMPT_SHARP_LEFT_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "급좌회전" },
  { I18N_NAV_PROMPT_SHARP_RIGHT_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "급우회전" },
  { I18N_NAV_PROMPT_U_TURN_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "유턴" },
  { I18N_NAV_PROMPT_ARRIVAL_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "도착" },
  { I18N_NAV_PROMPT_OFF_ROUTE_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "경로 이탈" },
  { I18N_NAV_PROMPT_UNKNOWN_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "알 수 없는 안내" },
  { I18N_NAV_UNIT_KM_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "km 후" },
  { I18N_NAV_UNIT_M_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "m 후" },
  { I18N_NAV_LEFT_FMT_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "남은 거리 %dm" },
  { I18N_CAMERA_REC_PREVIEW_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "미리보기" },
  { I18N_CAMERA_REC_PLAYBACK_ID, I18N_LV_FONT_MALGUNGOTHIC_32_ID, "재생" },
  { 0, 0, NULL }
};

static const lv_i18n_phrase_t ko_plurals_other[] = {

  { 0, 0, NULL }
};

static uint8_t ko_plural_fn(int32_t num)
{
  uint32_t n = op_n(num); UNUSED(n);
  uint32_t i = op_i(n); UNUSED(i);
  uint32_t v = op_v(n); UNUSED(v);

  if ((i == 1 && v == 0)) return LV_I18N_PLURAL_TYPE_ONE;
  return LV_I18N_PLURAL_TYPE_OTHER;
}

static const lv_i18n_lang_t ko_lang = {
  .locale_name = "ko",
  .singulars = ko_singulars,
  .plurals[LV_I18N_PLURAL_TYPE_OTHER] = ko_plurals_other,
  .locale_plural_fn = ko_plural_fn
};
const lv_i18n_language_pack_t lv_i18n_language_pack[] = {
  &zh_cn_lang,
  &en_lang,
  &ja_lang,
  &ko_lang,
NULL // End mark
};
////////////////////////////////////////////////////////////////////////////////

// Internal state
static const lv_i18n_language_pack_t * current_lang_pack;
static const lv_i18n_lang_t * current_lang;


/**
* Reset internal state. For testing.
*/
void __lv_i18n_reset(void)
{
  current_lang_pack = NULL;
  current_lang = NULL;
}

/**
* Set the languages for internationalization
* @param langs pointer to the array of languages. (Last element has to be `NULL`)
*/
int lv_i18n_init(const lv_i18n_language_pack_t * langs)
{
  if(langs == NULL) return -1;
  if(langs[0] == NULL) return -1;

  current_lang_pack = langs;
  current_lang = langs[0];     /*Automatically select the first language*/
  return 0;
  }

  /**
  * Change the localization (language)
  * @param l_name name of the translation locale to use. E.g. "en-GB"
  */
  int lv_i18n_set_locale(const char * l_name)
  {
  if(current_lang_pack == NULL) return -1;

  uint16_t i;

  for(i = 0; current_lang_pack[i] != NULL; i++) {
    // Found -> finish
    if(strcmp(current_lang_pack[i]->locale_name, l_name) == 0) {
      current_lang = current_lang_pack[i];
      return 0;
    }
  }

  return -1;
}

static uint16_t __lv_i18n_get_msg_id_by_name(const char * msg_name)
{
  if(msg_name == NULL) return 0xFFFF;

  for(uint16_t i = 0; msg_mapping[i].msg_name != NULL; i++) {
    if(strcmp(msg_mapping[i].msg_name, msg_name) == 0) {
      return msg_mapping[i].msg_id;
    }
  }

  return 0xFFFF; // Not found
}

static const char * __lv_i18n_get_text_core(const lv_i18n_phrase_t * trans, uint16_t msg_id)
{
  uint16_t i;
  for(i = 0; trans[i].translation != NULL; i++) {
    if(trans[i].msg_id == msg_id) {
      /*The msg_id has found. Check the translation*/
      if(trans[i].translation) return trans[i].translation;
    }
  }

  return NULL;
}


/**
* Get the translation from a message name
* @param msg_name message name
* @return the translation of `msg_name` on the set local
*/
const char * lv_i18n_get_text(const char * msg_name)
{
  if(current_lang == NULL) return msg_name;

  uint16_t msg_id = __lv_i18n_get_msg_id_by_name(msg_name);
  if(msg_id == 0xFFFF) return msg_name; // Message not found

  const lv_i18n_lang_t * lang = current_lang;
  const char * txt;

  // Search in current locale
  if(lang->singulars != NULL) {
    txt = __lv_i18n_get_text_core(lang->singulars, msg_id);
    if (txt != NULL) return txt;
  }

  // Try to fallback
  if(lang == current_lang_pack[0]) return msg_name;
  lang = current_lang_pack[0];

  // Repeat search for default locale
  if(lang->singulars != NULL) {
    txt = __lv_i18n_get_text_core(lang->singulars, msg_id);
    if (txt != NULL) return txt;
  }

  return msg_name;
}

/**
* Get the translation from a message name and apply the language's plural rule to get correct form
* @param msg_name message name
* @param num an integer to select the correct plural form
* @return the translation of `msg_name` on the set local
*/
const char * lv_i18n_get_text_plural(const char * msg_name, int32_t num)
{
  if(current_lang == NULL) return msg_name;

  uint16_t msg_id = __lv_i18n_get_msg_id_by_name(msg_name);
  if(msg_id == 0xFFFF) return msg_name; // Message not found

  const lv_i18n_lang_t * lang = current_lang;
  const char * txt;
  lv_i18n_plural_type_t ptype;

  // Search in current locale
  if(lang->locale_plural_fn != NULL) {
    ptype = lang->locale_plural_fn(num);

    if(lang->plurals[ptype] != NULL) {
      txt = __lv_i18n_get_text_core(lang->plurals[ptype], msg_id);
      if (txt != NULL) return txt;
    }
  }

  // Try to fallback
  if(lang == current_lang_pack[0]) return msg_name;
  lang = current_lang_pack[0];

  // Repeat search for default locale
  if(lang->locale_plural_fn != NULL) {
    ptype = lang->locale_plural_fn(num);

    if(lang->plurals[ptype] != NULL) {
      txt = __lv_i18n_get_text_core(lang->plurals[ptype], msg_id);
      if (txt != NULL) return txt;
    }
  }

  return msg_name;
}

static const lv_font_t * __lv_i18n_get_font_by_id(uint16_t font_id)
{
  for(uint16_t i = 0; font_mapping[i].font_ptr != NULL; i++) {
    if(font_mapping[i].font_id == font_id) {
      return font_mapping[i].font_ptr;
    }
  }

  return NULL;
}

/*
* Get the font for a message name
* @param msg_name message name
*/
const lv_font_t * lv_i18n_get_font(const char * msg_name)
{
  if(current_lang == NULL) return NULL;

  uint16_t msg_id = __lv_i18n_get_msg_id_by_name(msg_name);
  if(msg_id == 0xFFFF) return NULL; // Message not found

  const lv_i18n_lang_t * lang = current_lang;
  const lv_font_t * font = NULL;

  // Search in current locale singulars
  if(lang->singulars != NULL) {
    for(uint16_t i = 0; lang->singulars[i].translation != NULL; i++) {
      if(lang->singulars[i].msg_id == msg_id) {
        font = __lv_i18n_get_font_by_id(lang->singulars[i].font_id);
        return font;
      }
    }
  }

  // Search in current locale plurals for type ONE
  if(lang->plurals[LV_I18N_PLURAL_TYPE_ONE] != NULL) {
    for(uint16_t i = 0; lang->plurals[LV_I18N_PLURAL_TYPE_ONE][i].translation != NULL; i++) {
      if(lang->plurals[LV_I18N_PLURAL_TYPE_ONE][i].msg_id == msg_id) {
        font = __lv_i18n_get_font_by_id(lang->plurals[LV_I18N_PLURAL_TYPE_ONE][i].font_id);
        return font;
      }
    }
  }

  // Search in current locale plurals for type OTHER
  if(lang->plurals[LV_I18N_PLURAL_TYPE_OTHER] != NULL) {
    for(uint16_t i = 0; lang->plurals[LV_I18N_PLURAL_TYPE_OTHER][i].translation != NULL; i++) {
      if(lang->plurals[LV_I18N_PLURAL_TYPE_OTHER][i].msg_id == msg_id) {
        font = __lv_i18n_get_font_by_id(lang->plurals[LV_I18N_PLURAL_TYPE_OTHER][i].font_id);
        return font;
      }
    }
  }

  return NULL;
}

/**
* Get the name of the currently used locale.
* @return name of the currently used locale. E.g. "en-GB"
*/
const char * lv_i18n_get_current_locale(void)
{
  if(!current_lang) return NULL;
  return current_lang->locale_name;
}

/** 
 * Get the default locale
 * @return the default locale. E.g. "en_GB"
 */
GUI_WEAK const char * lv_i18n_get_default_locale(void)
{
  return "zh_cn";
}
