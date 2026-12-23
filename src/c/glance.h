#pragma once
#include <pebble.h>

// One line under the name of the game in the app menu (an "app glance"). Set when the
// game closes; it stays there until the next time. NULL or "" = only the name.
static char s_glance[48];

static void glance_reload_cb(AppGlanceReloadSession *session, size_t limit, void *ctx) {
  if (limit < 1 || !s_glance[0]) return;         // nothing added = the old line goes away
  AppGlanceResult r = app_glance_add_slice(session, (AppGlanceSlice){
    .layout = {.icon = APP_GLANCE_SLICE_DEFAULT_ICON, .subtitle_template_string = s_glance},
    .expiration_time = APP_GLANCE_SLICE_NO_EXPIRATION});
  if (r != APP_GLANCE_RESULT_SUCCESS) APP_LOG(APP_LOG_LEVEL_ERROR, "glance: %d", (int)r);
}

static void glance_set(const char *text) {
  snprintf(s_glance, sizeof(s_glance), "%s", text ? text : "");
  app_glance_reload(glance_reload_cb, NULL);
}
