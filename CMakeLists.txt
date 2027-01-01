cmake_minimum_required(VERSION 3.16)
project(facil_chiri_blog C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_executable(blog
  src/fio_runtime.c
  src/i18n.c
  src/util.c
  src/config.c
  src/embed.c
  src/markdown_ext.c
  src/html_enhance.c
  src/blog/blog_post.c
  src/blog/blog_assets.c
  src/blog/blog_store.c
  src/render/render_fmt.c
  src/render/render_layout.c
  src/render/render_pages.c
  src/render/render_music.c
  src/render/render_feeds.c
  src/main.c
  third_party/md4c/md4c.c
  third_party/md4c/md4c-html.c
  third_party/md4c/entity.c
)

target_include_directories(blog PRIVATE src third_party third_party/md4c)

if(WIN32)
  target_link_libraries(blog PRIVATE ws2_32 bcrypt crypt32)
  if(MINGW)
    target_link_libraries(blog PRIVATE pthread)
    target_compile_options(blog PRIVATE -O2 -Wall -Wextra -Wno-unused-function -Wno-unused-parameter)
  endif()
else()
  find_package(Threads REQUIRED)
  target_link_libraries(blog PRIVATE Threads::Threads m)
  target_compile_options(blog PRIVATE -O2 -Wall -Wextra -Wno-unused-function -Wno-unused-parameter)
endif()
