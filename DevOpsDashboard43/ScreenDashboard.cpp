// =============================================================================
//  DevOpsDashboard43
//  Screen 0: the dashboard. See ScreenDashboard.h.
//
//  Three areas, each a rounded panel of its own:
//    Computers (left)        half ring of the Poirot computers by state, one
//                            lv_arc per slice from 9 o'clock over the top to
//                            3 o'clock; "Error / Total" inside the ring, the
//                            legend with the counts and the status line below.
//    Queue (top right)       poirotQueueSummary: waiting / running.
//    Builds (bottom right)   demo values for now.
// =============================================================================
#include "ScreenDashboard.h"
#include "Theme.h"
#include "src/fonts/Fonts.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// --- Geometry (tile = 800 x 432, below the status bar) -----------------------
#define PAD         14             // around and between the panels
#define PANEL_R     12             // corner radius
#define TITLE_X     16
#define TITLE_Y     8

#define COMP_W      480            // Computers panel
#define COMP_H      (UI_TILE_H - 2 * PAD)
#define SIDE_X      (PAD + COMP_W + PAD)
#define SIDE_W      (UI_W - SIDE_X - PAD)
#define SIDE_H      ((COMP_H - PAD) / 2)

#define RING_OUT    190
#define RING_IN     154
#define RING_WIDTH  (RING_OUT - RING_IN)
#define RING_END_R  PANEL_R
#define RING_Y      56             // top of the ring in the panel
#define RING_GAP    1              // degrees of black between two slices

#define LEG_Y0      292            // centre of the first legend row
#define LEG_DY      48
#define LEG_X0      24             // left column
#define LEG_COL_W   204            // dot .. right edge of the count
#define LEG_COL_DX  228            // second column
#define STATUS_Y    372

#define ROW_Y0      94             // centre of the first row in Queue / Builds
#define ROW_DY      58

// Builds has no data source yet.
#define DEMO_BUILDS_WAITING 3000
#define DEMO_BUILDS_RUNNING 10

static lv_color_t sliceColor(int i) {
  switch (i) {
    case DASH_RUNNING: return COL_RUNNING;
    case DASH_WAITING: return COL_WAITING;
    case DASH_WARNING: return COL_WARNING;
    default:           return COL_ERROR;
  }
}

// Old data keeps a faint hint of its colour, so the slices stay tellable apart.
static lv_color_t shownColor(lv_color_t c, bool stale) {
  return stale ? lv_color_mix(c, COL_STALE, 40) : c;
}

static lv_obj_t* s_ring;                        // upper half and rounded ends
static lv_obj_t* s_empty;                       // grey ring while there is no data
static lv_obj_t* s_arc[DASH_STATUS_COUNT];
static lv_obj_t* s_ringEnd[2];
static lv_obj_t* s_dot[DASH_STATUS_COUNT];
static lv_obj_t* s_total;
static lv_obj_t* s_count[DASH_STATUS_COUNT];
static lv_obj_t* s_status;                      // one line at the bottom of Computers
static lv_obj_t* s_qDot[2];
static lv_obj_t* s_qVal[2];                     // Queue: waiting, running

static lv_obj_t* makeArc(lv_obj_t* parent, lv_color_t color) {
  lv_obj_t* a = lv_arc_create(parent);
  lv_obj_set_size(a, 2 * RING_OUT, 2 * RING_OUT);
  lv_obj_set_pos(a, 0, 0);
  lv_arc_set_rotation(a, 180);                  // 0 degrees = 9 o'clock
  lv_arc_set_bg_angles(a, 0, 180);
  lv_obj_remove_style(a, nullptr, LV_PART_KNOB);
  lv_obj_set_style_pad_all(a, 0, LV_PART_MAIN);
  lv_obj_set_style_arc_opa(a, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_arc_width(a, RING_WIDTH, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(a, false, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(a, color, LV_PART_INDICATOR);
  lv_obj_set_clickable(a, false);
  lv_arc_set_angles(a, 0, 0);
  return a;
}

static lv_obj_t* makeRingEnd(lv_obj_t* parent, int x) {
  lv_obj_t* clip = lv_obj_create(parent);
  lv_obj_remove_style_all(clip);
  lv_obj_set_size(clip, RING_WIDTH, RING_END_R);
  lv_obj_set_pos(clip, x, RING_OUT);
  lv_obj_set_scrollable(clip, false);
  lv_obj_set_clickable(clip, false);

  // Only the bottom half is visible, keeping the slice boundaries square.
  lv_obj_t* end = lv_obj_create(clip);
  lv_obj_remove_style_all(end);
  lv_obj_set_size(end, RING_WIDTH, 2 * RING_END_R);
  lv_obj_set_pos(end, 0, -RING_END_R);
  lv_obj_set_style_radius(end, RING_END_R, 0);
  lv_obj_set_style_bg_color(end, COL_LINE, 0);
  lv_obj_set_style_bg_opa(end, LV_OPA_COVER, 0);
  lv_obj_set_scrollable(end, false);
  lv_obj_set_clickable(end, false);
  return end;
}

static lv_obj_t* makeLabel(lv_obj_t* parent, const lv_font_t* font, lv_color_t color) {
  lv_obj_t* l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, color, 0);
  lv_label_set_text(l, "");
  return l;
}

static lv_obj_t* makeDot(lv_obj_t* parent, int x, int yc, lv_color_t color) {
  lv_obj_t* d = lv_obj_create(parent);
  lv_obj_remove_style_all(d);
  lv_obj_set_size(d, 16, 16);
  lv_obj_set_pos(d, x, yc - 8);
  lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(d, color, 0);
  lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
  return d;
}

// A rounded panel with a title and a thin line under it.
static lv_obj_t* makePanel(lv_obj_t* tile, int x, int y, int w, int h, const char* title) {
  lv_obj_t* p = lv_obj_create(tile);
  lv_obj_remove_style_all(p);
  lv_obj_set_size(p, w, h);
  lv_obj_set_pos(p, x, y);
  lv_obj_set_style_radius(p, PANEL_R, 0);
  lv_obj_set_style_bg_color(p, COL_PANEL, 0);
  lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
  lv_obj_set_style_border_color(p, COL_PANEL_BR, 0);
  lv_obj_set_style_border_width(p, 2, 0);
  lv_obj_set_scrollable(p, false);
  lv_obj_set_clickable(p, false);

  lv_obj_t* t = makeLabel(p, &inter_24, COL_ACCENT);
  lv_label_set_text(t, title);
  lv_obj_set_pos(t, TITLE_X, TITLE_Y);
  return p;
}

// Name on the left, value right-aligned at xRight; both centred on yc.
static lv_obj_t* makeRow(lv_obj_t* panel, int ph, int xName, int xRight, int pw, int yc,
                         const char* name) {
  lv_obj_t* n = makeLabel(panel, &inter_32, COL_TEXT);
  lv_label_set_text(n, name);
  lv_obj_align(n, LV_ALIGN_LEFT_MID, xName, yc - ph / 2);
  lv_obj_t* v = makeLabel(panel, &inter_32, COL_TEXT);
  lv_obj_align(v, LV_ALIGN_RIGHT_MID, -(pw - xRight), yc - ph / 2);
  return v;
}

static void createComputers(lv_obj_t* tile) {
  lv_obj_t* p = makePanel(tile, PAD, PAD, COMP_W, COMP_H, "Computers");

  // The arcs are full squares; the container clips them to the upper half.
  s_ring = lv_obj_create(p);
  lv_obj_remove_style_all(s_ring);
  lv_obj_set_size(s_ring, 2 * RING_OUT, RING_OUT + RING_END_R);
  lv_obj_set_pos(s_ring, (COMP_W - 2 * RING_OUT) / 2, RING_Y);
  lv_obj_set_scrollable(s_ring, false);
  lv_obj_set_clickable(s_ring, false);

  s_empty = makeArc(s_ring, COL_LINE);
  lv_arc_set_angles(s_empty, 0, 180);
  for (int i = 0; i < DASH_STATUS_COUNT; i++) s_arc[i] = makeArc(s_ring, sliceColor(i));
  s_ringEnd[0] = makeRingEnd(s_ring, 0);
  s_ringEnd[1] = makeRingEnd(s_ring, 2 * RING_OUT - RING_WIDTH);

  s_total = makeLabel(s_ring, &inter_sb_72, COL_TEXT);
  lv_obj_align(s_total, LV_ALIGN_BOTTOM_MID, 0, -30 - RING_END_R);
  lv_obj_t* caption = makeLabel(s_ring, &inter_20, COL_DIM);
  lv_label_set_text(caption, "Error / Total");
  lv_obj_align(caption, LV_ALIGN_BOTTOM_MID, 0, -4 - RING_END_R);

  // Legend 2 x 2: Waiting  Warning / Running  Error.
  for (int i = 0; i < DASH_STATUS_COUNT; i++) {
    const int x  = LEG_X0 + (i / 2) * LEG_COL_DX;
    const int yc = LEG_Y0 + (i % 2) * LEG_DY;
    s_dot[i]   = makeDot(p, x, yc, sliceColor(i));
    s_count[i] = makeRow(p, COMP_H, x + 26, x + LEG_COL_W, COMP_W, yc, DashData_Name(i));
  }

  s_status = makeLabel(p, &inter_20, COL_DIM);
  lv_obj_set_width(s_status, COMP_W - 2 * LEG_X0);
  lv_label_set_long_mode(s_status, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_pos(s_status, LEG_X0, STATUS_Y);
}

// Queue and Builds share the look: two rows, Waiting (blue) and Running (green).
static lv_obj_t* createSide(lv_obj_t* tile, int y, const char* title, lv_obj_t* dot[2],
                            lv_obj_t* val[2]) {
  lv_obj_t* p = makePanel(tile, SIDE_X, y, SIDE_W, SIDE_H, title);
  static const char* const NAMES[2] = { "Waiting", "Running" };
  const lv_color_t col[2] = { COL_WAITING, COL_RUNNING };
  for (int i = 0; i < 2; i++) {
    const int yc = ROW_Y0 + i * ROW_DY;
    lv_obj_t* d = makeDot(p, TITLE_X, yc, col[i]);
    lv_obj_t* v = makeRow(p, SIDE_H, TITLE_X + 26, SIDE_W - TITLE_X, SIDE_W, yc, NAMES[i]);
    if (dot) dot[i] = d;
    if (val) val[i] = v;
  }
  return p;
}

void ScreenDashboard_Create(lv_obj_t* tile) {
  createComputers(tile);
  createSide(tile, PAD, "Queue", s_qDot, s_qVal);

  lv_obj_t* val[2];
  createSide(tile, PAD + SIDE_H + PAD, "Builds with Poirots", nullptr, val);
  lv_label_set_text_fmt(val[0], "%u", (unsigned)DEMO_BUILDS_WAITING);
  lv_label_set_text_fmt(val[1], "%u", (unsigned)DEMO_BUILDS_RUNNING);
}

// "12 s", "3 min", "2 h"
static void formatAge(char* out, size_t cap, uint32_t sec) {
  if (sec < 90)        snprintf(out, cap, "%lu s", (unsigned long)sec);
  else if (sec < 5400) snprintf(out, cap, "%lu min", (unsigned long)(sec / 60));
  else                 snprintf(out, cap, "%lu h", (unsigned long)(sec / 3600));
}

static void statusLine(const ApiSnapshot& s, uint32_t ageS, char* out, size_t cap) {
  char age[16];
  formatAge(age, sizeof(age), ageS);
  switch (s.state) {
    case API_OFF:     snprintf(out, cap, "API not configured"); break;
    case API_NO_KEY:  snprintf(out, cap, "API key missing"); break;
    case API_WAITING: snprintf(out, cap, "%s", s.errorText[0] ? s.errorText : "waiting for data..."); break;
    case API_OK:      snprintf(out, cap, "updated %s ago", age); break;
    default:
      if (s.valid) snprintf(out, cap, "%s \xC2\xB7 data %s old", s.errorText, age);
      else         snprintf(out, cap, "%s", s.errorText);
      break;
  }
}

void ScreenDashboard_SetData(const ApiSnapshot& s) {
  const uint32_t ageS = s.valid ? (millis() - s.lastOkMs) / 1000UL : 0;
  const bool stale = s.valid &&
      (s.state == API_ERROR || ageS > (uint32_t)API_STALE_FACTOR * s.intervalSec);

  // The status line changes every second, the rest only with the data.
  char line[64];
  statusLine(s, ageS, line, sizeof(line));
  if (strcmp(lv_label_get_text(s_status), line) != 0) lv_label_set_text(s_status, line);

  const uint16_t cnt[DASH_STATUS_COUNT] = { s.waiting, s.running, s.warning, s.error };
  uint32_t key = (s.valid ? 1u : 0u) | (stale ? 2u : 0u) | ((uint32_t)s.total << 8);
  for (int i = 0; i < DASH_STATUS_COUNT; i++) key = key * 31u + cnt[i];
  key = key * 31u + s.queueWaiting;
  key = key * 31u + s.queueRunning;
  static uint32_t lastKey = 0;
  static bool     haveKey = false;
  if (haveKey && key == lastKey) return;
  haveKey = true;
  lastKey = key;

  const lv_color_t textCol = s.valid && !stale ? COL_TEXT : COL_DIM;

  uint32_t sum = 0;
  if (s.valid) for (int i = 0; i < DASH_STATUS_COUNT; i++) sum += cnt[i];

  lv_obj_set_hidden(s_empty, sum != 0);
  if (s.valid) lv_label_set_text_fmt(s_total, "%u / %u", (unsigned)s.error, (unsigned)s.total);
  else         lv_label_set_text(s_total, "- / -");
  lv_obj_set_style_text_color(s_total, textCol, 0);

  // Slices over 180 degrees, whole degrees (LV_USE_FLOAT is off). The running
  // angle is rounded, not each sweep, so the slices always fill the half ring.
  uint32_t acc = 0;
  lv_color_t endCol[2] = { COL_LINE, COL_LINE };
  bool haveSlice = false;
  for (int i = 0; i < DASH_STATUS_COUNT; i++) {
    const lv_color_t col = shownColor(sliceColor(i), stale);
    lv_obj_set_style_arc_color(s_arc[i], col, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s_dot[i], col, 0);

    const uint16_t v = s.valid ? cnt[i] : 0;
    const int a0 = sum ? (int)lroundf(180.0f * acc / sum) : 0;
    acc += v;
    const int a1 = sum ? (int)lroundf(180.0f * acc / sum) : 0;

    // The gap never eats more than a third of a small slice.
    int gap = a0 == 0 ? 0 : RING_GAP;
    if (gap * 3 > a1 - a0) gap = 0;
    const bool show = v && a1 - a0 > gap;
    lv_obj_set_hidden(s_arc[i], !show);
    if (show) {
      lv_arc_set_angles(s_arc[i], a0 + gap, a1);
      if (!haveSlice) endCol[0] = col;
      endCol[1] = col;
      haveSlice = true;
    }
  }

  for (int i = 0; i < 2; i++) lv_obj_set_style_bg_color(s_ringEnd[i], endCol[i], 0);

  for (int i = 0; i < DASH_STATUS_COUNT; i++) {
    if (s.valid) lv_label_set_text_fmt(s_count[i], "%u", (unsigned)cnt[i]);
    else         lv_label_set_text(s_count[i], "-");
    lv_obj_set_style_text_color(s_count[i], textCol, 0);
  }

  const uint32_t q[2] = { s.queueWaiting, s.queueRunning };
  const lv_color_t qCol[2] = { COL_WAITING, COL_RUNNING };
  for (int i = 0; i < 2; i++) {
    if (s.valid) lv_label_set_text_fmt(s_qVal[i], "%lu", (unsigned long)q[i]);
    else         lv_label_set_text(s_qVal[i], "-");
    lv_obj_set_style_text_color(s_qVal[i], textCol, 0);
    lv_obj_set_style_bg_color(s_qDot[i], shownColor(qCol[i], stale), 0);
  }
}
