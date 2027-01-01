# WiiMC's real menus on a PC. See host/README.md.
ROOT := ../..
SOURCE_DIRS := source/widgets source/libgui
DATA := data/images data/fonts data/lang
DEFINES := -DHOST_MEDIA -DHW_RVL -DGEKKO -Istubs -I$(ROOT)/source/mplayer
LIBS_EXTRA := -lmxml
SOURCES_EXTRA := app.cpp $(addprefix $(ROOT)/source/, menu.cpp youtube_menu.cpp gui.cpp theme.cpp \
	worker.cpp input.cpp settings.cpp filebrowser.cpp musicplaylist.cpp utils/gettext.cpp fileop.cpp \
	drivers/InputController.cpp drivers/Mutex.cpp drivers/Thread.cpp drivers/Cond.cpp \
	drivers/TouchGesture.cpp)
include host/preview.mk
