#include "i18n.h"

#include <ctype.h>

static const i18n_strings_s I18N_ZH = {
    .code = "zh",
    .html_lang = "zh-CN",
    .other_code = "en",
    .switch_label = "EN",
    .switch_title = "Switch to English",
    .theme_aria = "切换深浅主题",
    .search_aria = "搜索文章 (Ctrl+K)",
    .back_index = "首页",
    .toc_aria = "文章目录",
    .back_to_top = "回到顶部",
    .reading_fmt = "约 %d 分钟阅读",
    .copy_code = "复制代码",
    .not_found_title = "404",
    .not_found_text = "页面未找到…",
    .empty_posts = "暂无文章。",
    .post_nav_aria = "文章导航",
    .prev_post = "上一篇",
    .next_post = "下一篇",
    .powered_prefix = "由 ",
    .powered_suffix = " 驱动",
    .bangumi_label = "追番",
    .bangumi_title = "追番记录",
    .bangumi_desc = "我的 Bangumi 追番记录",
    .music_aria = "音乐播放器",
    .license_author = "作者",
    .license_label = "许可协议",
    .license_note = "除特别声明外，本站文章均采用 ",
};

static const i18n_strings_s I18N_EN = {
    .code = "en",
    .html_lang = "en-US",
    .other_code = "zh",
    .switch_label = "中文",
    .switch_title = "切换到中文",
    .theme_aria = "Toggle light / dark theme",
    .search_aria = "Search posts (Ctrl+K)",
    .back_index = "index",
    .toc_aria = "Table of contents",
    .back_to_top = "Back to top",
    .reading_fmt = "%d min read",
    .copy_code = "Copy code",
    .not_found_title = "404",
    .not_found_text = "Page Not Found…",
    .empty_posts = "No posts yet.",
    .post_nav_aria = "Post navigation",
    .prev_post = "Newer",
    .next_post = "Older",
    .powered_prefix = "Powered by ",
    .powered_suffix = "",
    .bangumi_label = "Anime",
    .bangumi_title = "Anime",
    .bangumi_desc = "My anime tracking list on Bangumi.",
    .music_aria = "Music player",
    .license_author = "Author",
    .license_label = "License",
    .license_note = "Unless otherwise noted, this post is licensed under ",
};

const i18n_strings_s *i18n_get(blog_lang_e lang) {
  return (lang == BLOG_LANG_EN) ? &I18N_EN : &I18N_ZH;
}

blog_lang_e i18n_parse_lang(const char *s, size_t len, blog_lang_e fallback) {
  if (!s || len < 2)
    return fallback;
  char c0 = (char)tolower((unsigned char)s[0]);
  char c1 = (char)tolower((unsigned char)s[1]);
  if (c0 == 'e' && c1 == 'n')
    return BLOG_LANG_EN;
  if (c0 == 'z' && c1 == 'h')
    return BLOG_LANG_ZH;
  return fallback;
}
