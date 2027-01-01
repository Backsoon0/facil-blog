ifeq ($(origin CC),default)
  CC := gcc
endif
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wno-unused-function -Wno-unused-parameter -MMD -MP -Isrc -Ithird_party -Ithird_party/md4c

ifeq ($(OS),Windows_NT)
  TARGET := blog.exe
  LDFLAGS += -lws2_32 -lbcrypt -lcrypt32 -lpthread
  RM_CMD := del /Q
else
  TARGET := blog
  LDFLAGS += -lpthread -lm
  RM_CMD := rm -f
endif

SRCS := src/fio_runtime.c src/i18n.c src/util.c src/config.c src/embed.c src/markdown_ext.c src/html_enhance.c \
        src/blog/blog_post.c src/blog/blog_assets.c src/blog/blog_store.c \
        src/render/render_fmt.c src/render/render_layout.c src/render/render_pages.c src/render/render_music.c src/render/render_feeds.c \
        src/main.c \
        third_party/md4c/md4c.c third_party/md4c/md4c-html.c third_party/md4c/entity.c
OBJS := $(SRCS:.c=.o)
DEPS := $(OBJS:.o=.d)

.PHONY: all run minify clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $@ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

-include $(DEPS)

minify:
	python scripts/minify.py

run: $(TARGET)
	./$(TARGET) -p 3000 -v

clean:
	rm -f $(OBJS) $(DEPS) $(TARGET)
