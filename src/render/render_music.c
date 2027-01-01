#include "render_internal.h"

#include <stdio.h>

char *render_music_partial(const blog_snapshot_s *snap, blog_lang_e lang) {
  const blog_config_s *cfg = &snap->config;
  const i18n_strings_s *ti = i18n_get(lang);
  int has_local = cfg->music_local_enabled ? 1 : 0;
  int has_meting = (cfg->music_meting_enabled && cfg->music_meting_api[0] &&
                    cfg->music_meting_id[0])
                       ? 1
                       : 0;

  const char *t_player = ti->music_aria;
  const char *t_no_playing = ti->music_no_playing;
  const char *t_lrc_short = ti->music_lrc_short;
  const char *t_lrc_title = ti->music_lrc_title;
  const char *t_mute = ti->music_mute;
  const char *t_mode = ti->music_mode;
  const char *t_prev = ti->music_prev;
  const char *t_play = ti->music_play;
  const char *t_next = ti->music_next;
  const char *t_list = ti->music_list;
  const char *t_local = ti->music_local;
  const char *t_filter = ti->music_filter;
  const char *t_no_songs = ti->music_empty;
  const char *t_fl_label = ti->music_fl_label;
  const char *t_fl_close = ti->music_fl_close;

  char *out = NULL;
  out = BSTR_LIT(out, "<div class=\"music-panel\" id=\"music-panel\" role=\"dialog\" "
                      "aria-modal=\"false\" aria-label=\"");
  out = blog_bstr_append_html_esc_cstr(out, t_player);
  out = BSTR_LIT(out, "\">");

  /* Top row: circular cover + title/artist + lyrics toggle */
  out = BSTR_LIT(
      out,
      "<div class=\"music-top\">"
      "<div class=\"music-cover\">"
      "<img class=\"music-cover-img\" alt=\"\" referrerpolicy=\"strict-origin-when-cross-origin\" decoding=\"async\">"
      "<svg class=\"music-cover-fallback\" width=\"16\" height=\"16\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
      "<path d=\"M6.5 11.75V4.25L13 2.75V10.25\" stroke=\"currentColor\" stroke-width=\"1.35\" stroke-linecap=\"round\" stroke-linejoin=\"round\"></path>"
      "<circle cx=\"4.75\" cy=\"11.75\" r=\"1.75\" stroke=\"currentColor\" stroke-width=\"1.35\"></circle>"
      "<circle cx=\"11.25\" cy=\"10.25\" r=\"1.75\" stroke=\"currentColor\" stroke-width=\"1.35\"></circle>"
      "</svg></div>"
      "<div class=\"music-meta\">"
      "<div class=\"music-title\">");
  out = blog_bstr_append_html_esc_cstr(out, t_no_playing);
  out = BSTR_LIT(out, "</div><div class=\"music-artist\"></div></div>");

  if (cfg->music_show_lyrics) {
    out = BSTR_LIT(out, "<button type=\"button\" class=\"music-icon-btn music-lrc-btn\" "
                        "data-music-act=\"lrc\" title=\"");
    out = blog_bstr_append_html_esc_cstr(out, t_lrc_title);
    out = BSTR_LIT(out, "\" aria-label=\"");
    out = blog_bstr_append_html_esc_cstr(out, t_lrc_title);
    out = BSTR_LIT(out, "\">");
    out = blog_bstr_append_html_esc_cstr(out, t_lrc_short);
    out = BSTR_LIT(out, "</button>");
  }
  out = BSTR_LIT(out, "</div>");

  /* Progress & volume */
  out = BSTR_LIT(
      out,
      "<div class=\"music-progress-wrap\">"
      "<div class=\"music-slider\" data-music-el=\"prog\" role=\"slider\" aria-valuemin=\"0\" aria-valuemax=\"100\" aria-valuenow=\"0\" tabindex=\"0\">"
      "<div class=\"music-slider-track\"><div class=\"music-slider-fill\" data-music-el=\"prog-fill\"></div></div></div>"
      "<div class=\"music-time-row\">"
      "<span data-music-el=\"time\">0:00 / 0:00</span>"
      "<div class=\"music-volume\">"
      "<button type=\"button\" class=\"music-icon-btn music-vol-btn\" data-music-act=\"mute\" title=\"");
  out = blog_bstr_append_html_esc_cstr(out, t_mute);
  out = BSTR_LIT(out, "\" aria-label=\"");
  out = blog_bstr_append_html_esc_cstr(out, t_mute);
  out = BSTR_LIT(
      out,
      "\"><svg width=\"13\" height=\"13\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
      "<path d=\"M3 6.2H5.6L8.8 3.5V12.5L5.6 9.8H3V6.2Z\" stroke=\"currentColor\" stroke-width=\"1.25\" stroke-linejoin=\"round\"></path>"
      "<path class=\"vol-wave\" d=\"M11 5.6C11.9 6.5 11.9 9.5 11 10.4\" stroke=\"currentColor\" stroke-width=\"1.25\" stroke-linecap=\"round\"></path>"
      "<path class=\"vol-mute\" d=\"M11 6L13.8 10M13.8 6L11 10\" stroke=\"currentColor\" stroke-width=\"1.25\" stroke-linecap=\"round\" style=\"display:none\"></path>"
      "</svg></button>"
      "<div class=\"music-slider music-vol-slider\" data-music-el=\"vol\" role=\"slider\" aria-valuemin=\"0\" aria-valuemax=\"100\" tabindex=\"0\">"
      "<div class=\"music-slider-track\"><div class=\"music-slider-fill\" data-music-el=\"vol-fill\"></div></div></div>"
      "</div></div></div>");

  /* Controls row */
  out = BSTR_LIT(out, "<div class=\"music-controls\">");

  out = BSTR_LIT(out, "<button type=\"button\" class=\"music-icon-btn\" data-music-act=\"mode\" title=\"");
  out = blog_bstr_append_html_esc_cstr(out, t_mode);
  out = BSTR_LIT(out, "\" aria-label=\"");
  out = blog_bstr_append_html_esc_cstr(out, t_mode);
  out = BSTR_LIT(
      out,
      "\">"
      "<svg class=\"ico-mode-list\" width=\"15\" height=\"15\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
      "<path d=\"M11.5 2.5L13.5 4.5L11.5 6.5M2.5 7.5V6C2.5 5.17 3.17 4.5 4 4.5H13.5M4.5 13.5L2.5 11.5L4.5 9.5M13.5 8.5V10C13.5 10.83 12.83 11.5 12 11.5H2.5\" stroke=\"currentColor\" stroke-width=\"1.25\" stroke-linecap=\"round\" stroke-linejoin=\"round\"></path>"
      "</svg>"
      "<svg class=\"ico-mode-one\" width=\"15\" height=\"15\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\" style=\"display:none\">"
      "<path d=\"M11.5 2.5L13.5 4.5L11.5 6.5M2.5 7.5V6C2.5 5.17 3.17 4.5 4 4.5H13.5M4.5 13.5L2.5 11.5L4.5 9.5M13.5 8.5V10C13.5 10.83 12.83 11.5 12 11.5H2.5M8 6.4V9.8M7.1 7.1L8 6.4\" stroke=\"currentColor\" stroke-width=\"1.2\" stroke-linecap=\"round\" stroke-linejoin=\"round\"></path>"
      "</svg>"
      "<svg class=\"ico-mode-random\" width=\"15\" height=\"15\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\" style=\"display:none\">"
      "<path d=\"M2.5 4.5H4.8L10.5 11.5H13.5M11.7 9.8L13.5 11.5L11.7 13.2M2.5 11.5H4.8L6.6 9.3M9.1 6.2L10.5 4.5H13.5M11.7 2.8L13.5 4.5L11.7 6.2\" stroke=\"currentColor\" stroke-width=\"1.25\" stroke-linecap=\"round\" stroke-linejoin=\"round\"></path>"
      "</svg></button>");

  out = BSTR_LIT(out, "<button type=\"button\" class=\"music-icon-btn\" data-music-act=\"prev\" title=\"");
  out = blog_bstr_append_html_esc_cstr(out, t_prev);
  out = BSTR_LIT(out, "\" aria-label=\"");
  out = blog_bstr_append_html_esc_cstr(out, t_prev);
  out = BSTR_LIT(
      out,
      "\"><svg width=\"15\" height=\"15\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
      "<rect x=\"3.5\" y=\"3.5\" width=\"1.4\" height=\"9\" rx=\"0.6\" fill=\"currentColor\"></rect>"
      "<path d=\"M12.2 3.8L5.8 8L12.2 12.2V3.8Z\" fill=\"currentColor\"></path>"
      "</svg></button>");

  out = BSTR_LIT(out, "<button type=\"button\" class=\"music-icon-btn music-play-btn\" data-music-act=\"play\" title=\"");
  out = blog_bstr_append_html_esc_cstr(out, t_play);
  out = BSTR_LIT(out, "\" aria-label=\"");
  out = blog_bstr_append_html_esc_cstr(out, t_play);
  out = BSTR_LIT(
      out,
      "\"><svg class=\"ico-play\" width=\"14\" height=\"14\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
      "<path d=\"M5 3.5L12.5 8L5 12.5V3.5Z\" fill=\"currentColor\"></path></svg>"
      "<svg class=\"ico-pause\" width=\"14\" height=\"14\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\" style=\"display:none\">"
      "<rect x=\"4.5\" y=\"3.5\" width=\"2.5\" height=\"9\" rx=\"0.7\" fill=\"currentColor\"></rect>"
      "<rect x=\"9\" y=\"3.5\" width=\"2.5\" height=\"9\" rx=\"0.7\" fill=\"currentColor\"></rect></svg></button>");

  out = BSTR_LIT(out, "<button type=\"button\" class=\"music-icon-btn\" data-music-act=\"next\" title=\"");
  out = blog_bstr_append_html_esc_cstr(out, t_next);
  out = BSTR_LIT(out, "\" aria-label=\"");
  out = blog_bstr_append_html_esc_cstr(out, t_next);
  out = BSTR_LIT(
      out,
      "\"><svg width=\"15\" height=\"15\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
      "<rect x=\"11.1\" y=\"3.5\" width=\"1.4\" height=\"9\" rx=\"0.6\" fill=\"currentColor\"></rect>"
      "<path d=\"M3.8 3.8L10.2 8L3.8 12.2V3.8Z\" fill=\"currentColor\"></path>"
      "</svg></button>");

  out = BSTR_LIT(out, "<button type=\"button\" class=\"music-icon-btn\" data-music-act=\"list\" title=\"");
  out = blog_bstr_append_html_esc_cstr(out, t_list);
  out = BSTR_LIT(out, "\" aria-label=\"");
  out = blog_bstr_append_html_esc_cstr(out, t_list);
  out = BSTR_LIT(
      out,
      "\"><svg width=\"15\" height=\"15\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
      "<path d=\"M2.5 4.5H13.5M2.5 8H13.5M2.5 11.5H9.5\" stroke=\"currentColor\" stroke-width=\"1.35\" stroke-linecap=\"round\"></path>"
      "</svg></button></div>");

  out = BSTR_LIT(out, "<div class=\"music-status\" data-music-el=\"status\"></div>");

  /* Lyrics drawer */
  if (cfg->music_show_lyrics) {
    out = BSTR_LIT(out, "<div class=\"music-drawer\" data-music-el=\"lrc-drawer\">"
                        "<div class=\"music-lyrics-viewport\" data-music-el=\"lrc-viewport\"></div></div>");
  }

  /* Playlist drawer (pre-rendered local tracks when enabled) */
  out = BSTR_LIT(out, "<div class=\"music-drawer\" data-music-el=\"list-drawer\">"
                      "<div class=\"music-list-toolbar\">");
  if (has_local && has_meting) {
    out = BSTR_LIT(out, "<div class=\"music-sources\">"
                        "<button type=\"button\" class=\"music-source-btn is-active\" data-music-src=\"local\">");
    out = blog_bstr_append_html_esc_cstr(out, t_local);
    out = BSTR_LIT(out, "</button>"
                        "<button type=\"button\" class=\"music-source-btn\" data-music-src=\"meting\">Meting</button>"
                        "</div>");
  }
  out = BSTR_LIT(out, "<input type=\"search\" class=\"music-filter\" data-music-el=\"filter\" autocomplete=\"off\" placeholder=\"");
  out = blog_bstr_append_html_esc_cstr(out, t_filter);
  out = BSTR_LIT(out, "\"></div><div class=\"music-playlist\" data-music-el=\"playlist\" role=\"listbox\">");

  if (!has_local) {
    /* Meting-only mode: list is populated dynamically when player opens */
  } else if (snap->music_track_count == 0) {
    out = BSTR_LIT(out, "<div class=\"music-lyrics-empty\">");
    out = blog_bstr_append_html_esc_cstr(out, t_no_songs);
    out = BSTR_LIT(out, "</div>");
  } else {
    char ibuf[24];
    for (size_t i = 0; i < snap->music_track_count; ++i) {
      const blog_music_track_s *tr = &snap->music_tracks[i];
      snprintf(ibuf, sizeof(ibuf), "%zu", i);
      out = BSTR_LIT(out, "<button type=\"button\" class=\"music-track-item\" role=\"option\" aria-selected=\"false\" data-index=\"");
      out = BSTR_CSTR(out, ibuf);
      out = BSTR_LIT(out, "\" data-url=\"");
      out = blog_bstr_append_html_esc_cstr(out, tr->url);
      if (tr->cover && tr->cover[0]) {
        out = BSTR_LIT(out, "\" data-cover=\"");
        out = blog_bstr_append_html_esc_cstr(out, tr->cover);
      }
      if (tr->lrc && tr->lrc[0]) {
        out = BSTR_LIT(out, "\" data-lrc=\"");
        out = blog_bstr_append_html_esc_cstr(out, tr->lrc);
      }
      out = BSTR_LIT(out, "\"><span class=\"music-track-name\">");
      out = blog_bstr_append_html_esc_cstr(out, tr->name);
      out = BSTR_LIT(out, "</span><span class=\"music-track-artist\">");
      out = blog_bstr_append_html_esc_cstr(out, tr->artist);
      out = BSTR_LIT(out, "</span></button>");
    }
  }
  out = BSTR_LIT(out, "</div></div></div>");

  /* Fallback FAB for pages without header #music-toggle (e.g., post pages) */
  out = BSTR_LIT(out, "<button type=\"button\" id=\"music-fab\" class=\"music-fab\" aria-label=\"");
  out = blog_bstr_append_html_esc_cstr(out, t_player);
  out = BSTR_LIT(out, "\" title=\"");
  out = blog_bstr_append_html_esc_cstr(out, t_player);
  out = BSTR_LIT(
      out,
      "\"><svg width=\"15\" height=\"15\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
      "<path d=\"M6.5 11.75V4.25L13 2.75V10.25\" stroke=\"currentColor\" stroke-width=\"1.35\" stroke-linecap=\"round\" stroke-linejoin=\"round\"></path>"
      "<circle cx=\"4.75\" cy=\"11.75\" r=\"1.75\" stroke=\"currentColor\" stroke-width=\"1.35\"></circle>"
      "<circle cx=\"11.25\" cy=\"10.25\" r=\"1.75\" stroke=\"currentColor\" stroke-width=\"1.35\"></circle>"
      "</svg></button>");

  /* Floating bottom lyrics container */
  if (cfg->music_floating_lyrics) {
    out = BSTR_LIT(out, "<div id=\"floating-lyrics\" class=\"floating-lyrics\" role=\"region\" aria-label=\"");
    out = blog_bstr_append_html_esc_cstr(out, t_fl_label);
    out = BSTR_LIT(out, "\"><div class=\"floating-lyrics-panel\">"
                        "<div class=\"floating-lyrics-viewport\"><div class=\"floating-lyrics-track\"></div></div>"
                        "<button type=\"button\" class=\"floating-lyrics-close\" aria-label=\"");
    out = blog_bstr_append_html_esc_cstr(out, t_fl_close);
    out = BSTR_LIT(out, "\" title=\"");
    out = blog_bstr_append_html_esc_cstr(out, t_fl_close);
    out = BSTR_LIT(
        out,
        "\"><svg width=\"13\" height=\"13\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
        "<path d=\"M4 4L12 12M12 4L4 12\" stroke=\"currentColor\" stroke-width=\"1.4\" stroke-linecap=\"round\"></path>"
        "</svg></button></div></div>");
  }
  return out;
}
