#---------------------------------------------------------------------------------
# Clear the implicit built in rules
#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------
ifeq ($(strip $(DEVKITPPC)),)
$(error "Please set DEVKITPPC in your environment. export DEVKITPPC=<path to>devkitPPC")
endif

include $(DEVKITPRO)/libogc2/wii_rules
export	FREETYPE_CFLAGS 	:=	`$(DEVKITPRO)/portlibs/ppc/bin/powerpc-eabi-pkg-config --cflags freetype2`
export	FREETYPE_LIBS	:=	`$(DEVKITPRO)/portlibs/ppc/bin/powerpc-eabi-pkg-config --libs freetype2`

#---------------------------------------------------------------------------------
# TARGET is the name of the output
# BUILD is the directory where object files & intermediate files will be placed
# SOURCES is a list of directories containing source code
# INCLUDES is a list of directories containing extra header files
#---------------------------------------------------------------------------------
MPLAYER		:=	$(CURDIR)/source/mplayer
TARGET		:=	wiimc
TARGETDIR	:=	executables
BUILD		:=	build
SOURCES		:=	source source/libgui source/widgets source/drivers source/drivers/ogc source/drivers/ogc/wii \
				source/utils source/utils/unzip
DATA		:=	source/images source/lang source/fonts
INCLUDES	:=	source source/mplayer

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------

# Compile settings, NTFS = 191KB, EXT2 = 91KB, Full = 282KB
ENABLE_NTFS                   = 1
ENABLE_EXT2                   = 0

# __FILE__ names sources relative to the repository, not the build machine
export PREFIXMAP	:=	-ffile-prefix-map=$(if $(filter build,$(notdir $(CURDIR))),$(patsubst %/build,%,$(CURDIR)),$(CURDIR))/=

CFLAGS		=	-g -O3 -Wall $(MACHDEP) $(INCLUDE) $(FREETYPE_CFLAGS) \
				-D_FILE_OFFSET_BITS=64 -D_LARGEFILE_SOURCE -Wframe-larger-than=8192 \
				$(PREFIXMAP)
CXXFLAGS	=	$(CFLAGS)
LDFLAGS		=	-g $(MACHDEP) -Wl,-Map,$(notdir $@).map
LDFLAGS		+=	-L../buildtools
# source/utils/tls.c shares one parsed CA bundle with FFmpeg's connections
LDFLAGS		+=	-Wl,--wrap=mbedtls_x509_crt_parse_file,--wrap=mbedtls_ssl_conf_ca_chain
# source/networkop.cpp runs host name lookups one at a time
LDFLAGS		+=	-Wl,--wrap=net_gethostbyname
# source/utils/clock.cpp corrects the time of day
LDFLAGS		+=	-Wl,--wrap=__syscall_gettod_r,--wrap=__syscall_clock_gettime

#---------------------------------------------------------------------------------
# any extra libraries we wish to link with the project
#---------------------------------------------------------------------------------
LIBS    := -lmplayerwii -lavformat -lavcodec -lswscale -lswresample -lavutil \
                        -lmbedtls -lmbedx509 -lmbedcrypto -lnetcompat \
                        -ljpeg -ldi -liso9660 -liconv -lpng -lz -lmxml $(FREETYPE_LIBS) -lsmb2 \
                        -lfat -lwiikeyboard -lwiiuse -lbte -logc -ltinysmb

ifeq ($(ENABLE_NTFS), 1)
CFLAGS += -DWANT_NTFS
# ahead of libfat and libogc, which it uses
LIBS := $(subst -lfat,-lntfs -lfat,$(LIBS))
endif

ifeq ($(ENABLE_EXT2), 1)
CFLAGS += -DWANT_EXT2
LIBS += -lext2fs
endif

#---------------------------------------------------------------------------------
# list of directories containing libraries, this must be the top level containing
# include and lib
#---------------------------------------------------------------------------------
LIBDIRS	:= $(PORTLIBS)


#---------------------------------------------------------------------------------
# no real need to edit anything past this point unless you need to add additional
# rules for different file extensions
#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

export OUTPUT	:=	$(CURDIR)/$(TARGETDIR)/$(TARGET)

#---------------------------------------------------------------------------------
# vendored libraries (source/lib/) are built into a prefix inside the build directory
#---------------------------------------------------------------------------------
LIBSRC		:=	$(CURDIR)/source/lib
EXTBUILD	:=	$(CURDIR)/$(BUILD)/external-build
export EXTPREFIX :=	$(CURDIR)/$(BUILD)/external
EXTLIBS		:=	$(EXTPREFIX)/lib/libiconv.a
# BSD sockets over libogc2's, for FFmpeg's https
NETCOMPAT	:=	$(LIBSRC)/netcompat
NETCOMPATLIB	:=	$(EXTPREFIX)/lib/libnetcompat.a
NETCOMPATHDRS	:=	$(wildcard $(NETCOMPAT)/include/*.h $(NETCOMPAT)/include/*/*.h)
EXTLIBS		+=	$(NETCOMPATLIB)
# mbedTLS: library sources split into the three archives upstream builds
MBEDTLS		:=	$(LIBSRC)/mbedtls
MBEDTLSLIBS	:=	$(EXTPREFIX)/lib/libmbedtls.a $(EXTPREFIX)/lib/libmbedx509.a $(EXTPREFIX)/lib/libmbedcrypto.a
MBEDTLS_SRC	:=	$(notdir $(wildcard $(MBEDTLS)/library/*.c))
MBEDTLS_X509	:=	$(filter x509%.c pkcs7.c,$(MBEDTLS_SRC))
MBEDTLS_TLS	:=	$(filter ssl%.c mps%.c debug.c net_sockets.c,$(MBEDTLS_SRC))
MBEDTLS_CRYPTO	:=	$(filter-out $(MBEDTLS_X509) $(MBEDTLS_TLS),$(MBEDTLS_SRC))
mbedtls_objs	=	$(patsubst %.c,$(EXTBUILD)/mbedtls/%.o,$(1))
EXTLIBS		+=	$(MBEDTLSLIBS)
# libraries built in this tree, so the DOL relinks when one of them changes
export LINKDEPS	=	$(MPLAYER)/libmplayerwii.a $(FFMPEGLIBS) $(EXTLIBS)
EXTCONFIGURE	:=	--quiet --host=powerpc-eabi --prefix=$(EXTPREFIX) --disable-shared \
				--enable-static --disable-nls CFLAGS="-O2 $(MACHDEP) -fno-asynchronous-unwind-tables"
# FFmpeg 9.0.2 (source/lib/ffmpeg) is configured and built out of tree, with
# the options in source/lib/ffmpeg-wii.mak, and installed with the others
include $(LIBSRC)/ffmpeg-wii.mak
FFSRC		:=	$(LIBSRC)/ffmpeg
FFBUILD		:=	$(EXTBUILD)/ffmpeg
FFMPEGLIBS	:=	$(foreach lib,avformat avcodec swscale swresample avutil,$(EXTPREFIX)/lib/lib$(lib).a)
FFMPEGFILES	:=	$(wildcard $(addprefix $(FFSRC)/,lib*/*.[chS] lib*/*/*.[chS] lib*/*/*/*.[chS]))

export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
					$(foreach dir,$(DATA),$(CURDIR)/$(dir))
export DEPSDIR	:=	$(CURDIR)/$(BUILD)

#---------------------------------------------------------------------------------
# automatically build a list of object files for our project
#---------------------------------------------------------------------------------
CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
# WiiMC plays no GuiSound streams, so libgui's Ogg player (and Tremor) is left out
CPPFILES	:=	$(filter-out GuiSoundOggPlayer.cpp,$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp))))
sFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.S)))
# language files are compiled to message catalogs, which are linked in as they are
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.ttf) \
					$(patsubst %.lang,%.mo,$(wildcard $(dir)/*.lang)) $(wildcard $(dir)/*.png) \
					$(wildcard $(dir)/*.jpg)))

#---------------------------------------------------------------------------------
# use CXX for linking C++ projects, CC for standard C
#---------------------------------------------------------------------------------
ifeq ($(strip $(CPPFILES)),)
	export LD	:=	$(CC)
else
	export LD	:=	$(CXX)
endif

export OFILES_BIN	:=	$(addsuffix .o,$(BINFILES))
export OFILES_SOURCES := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(sFILES:.s=.o) $(SFILES:.S=.o)
export OFILES := $(OFILES_BIN) $(OFILES_SOURCES)

export HFILES := $(addsuffix .h,$(subst .,_,$(BINFILES)))

#---------------------------------------------------------------------------------
# build a list of include paths
#---------------------------------------------------------------------------------
export INCLUDE	:=	$(foreach dir,$(INCLUDES), -iquote $(CURDIR)/$(dir)) \
					$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
					-I$(CURDIR)/$(BUILD) \
					-I$(EXTPREFIX)/include \
					-I$(LIBOGC_INC)

#---------------------------------------------------------------------------------
# build a list of library paths
#---------------------------------------------------------------------------------

export LIBPATHS	:= -L$(LIBOGC_LIB) $(foreach dir,$(LIBDIRS),-L$(dir)/lib) \
				-L$(EXTPREFIX)/lib \
				-L$(MPLAYER)/

export OUTPUT	:=	$(CURDIR)/$(TARGETDIR)/$(TARGET)
.PHONY: $(BUILD) clean forwarder

#---------------------------------------------------------------------------------
$(BUILD): $(EXTLIBS) $(FFMPEGLIBS)
	@[ -d $(TARGETDIR) ] || mkdir -p $(TARGETDIR)
	$(MAKE) -C source/mplayer -f Makefile
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

#---------------------------------------------------------------------------------
# libiconv: only libcharset and lib/ are built
$(EXTPREFIX)/lib/libiconv.a:
	@rm -rf $(EXTBUILD)/libiconv; mkdir -p $(EXTBUILD)/libiconv
	cd $(EXTBUILD)/libiconv && $(LIBSRC)/libiconv/configure $(EXTCONFIGURE)
	$(MAKE) -C $(EXTBUILD)/libiconv lib/localcharset.h
	$(MAKE) -C $(EXTBUILD)/libiconv/lib
	$(MAKE) -C $(EXTBUILD)/libiconv/lib install-lib libdir=$(EXTPREFIX)/lib includedir=$(EXTPREFIX)/include
	@mkdir -p $(EXTPREFIX)/include
	cp $(EXTBUILD)/libiconv/include/iconv.h.inst $(EXTPREFIX)/include/iconv.h

# the headers go in their own folder, which only FFmpeg searches
$(NETCOMPATLIB): $(NETCOMPAT)/netcompat.c $(NETCOMPATHDRS)
	@mkdir -p $(@D) $(EXTBUILD)/netcompat $(EXTPREFIX)/include/netcompat
	cp -r $(NETCOMPAT)/include/. $(EXTPREFIX)/include/netcompat/
	$(CC) -O2 -Wall $(MACHDEP) $(PREFIXMAP) -I$(NETCOMPAT)/include -I$(LIBOGC_INC) \
		-c $< -o $(EXTBUILD)/netcompat/netcompat.o
	rm -f $@
	$(AR) -rc $@ $(EXTBUILD)/netcompat/netcompat.o

# mbedTLS, configured by its committed include/mbedtls/mbedtls_config.h;
# libmbedcrypto also gets the Wii's clock and entropy source
MBEDTLS_CFLAGS	:=	-O2 -Wall $(MACHDEP) $(PREFIXMAP) -fno-asynchronous-unwind-tables \
				-I$(MBEDTLS)/include -I$(LIBOGC_INC)

$(EXTBUILD)/mbedtls/%.o: $(MBEDTLS)/library/%.c $(MBEDTLS)/include/mbedtls/mbedtls_config.h
	@mkdir -p $(@D)
	$(CC) $(MBEDTLS_CFLAGS) -c $< -o $@

$(EXTBUILD)/mbedtls/platform_wii.o: $(LIBSRC)/mbedtls-wii/platform_wii.c $(MBEDTLS)/include/mbedtls/mbedtls_config.h
	@mkdir -p $(@D)
	$(CC) $(MBEDTLS_CFLAGS) -c $< -o $@

$(EXTPREFIX)/lib/libmbedcrypto.a: $(call mbedtls_objs,$(MBEDTLS_CRYPTO)) $(EXTBUILD)/mbedtls/platform_wii.o
$(EXTPREFIX)/lib/libmbedx509.a: $(call mbedtls_objs,$(MBEDTLS_X509))
$(EXTPREFIX)/lib/libmbedtls.a: $(call mbedtls_objs,$(MBEDTLS_TLS))
# headers are installed once, not by each archive rule, so parallel jobs
# don't copy over each other
MBEDTLSHDR	:=	$(EXTPREFIX)/include/mbedtls/mbedtls_config.h
$(MBEDTLSHDR): $(wildcard $(MBEDTLS)/include/mbedtls/*.h $(MBEDTLS)/include/psa/*.h)
	@mkdir -p $(EXTPREFIX)/include
	rm -rf $(EXTPREFIX)/include/mbedtls $(EXTPREFIX)/include/psa
	cp -r $(MBEDTLS)/include/mbedtls $(MBEDTLS)/include/psa $(EXTPREFIX)/include/

$(MBEDTLSLIBS): $(MBEDTLSHDR)
	@mkdir -p $(@D)
	rm -f $@
	$(AR) -rc $@ $(filter %.o,$^)

# FFmpeg 9: reconfigured from scratch when its options change, rebuilt and
# reinstalled when any of its sources change. VPATH is WiiMC's, not FFmpeg's.
$(FFBUILD)/ffbuild/config.mak: $(LIBSRC)/ffmpeg-wii.mak $(FFSRC)/configure $(MBEDTLSLIBS) $(NETCOMPATLIB)
	@rm -rf $(FFBUILD); mkdir -p $(FFBUILD)
	cd $(FFBUILD) && $(FFSRC)/configure $(FFMPEG_CONFIGURE) > configure.log || { tail -30 configure.log; false; }
	# keep the configure line, with its local paths, out of the binary
	sed -i 's/^#define FFMPEG_CONFIGURATION .*/#define FFMPEG_CONFIGURATION ""/' $(FFBUILD)/config.h

$(firstword $(FFMPEGLIBS)): $(FFBUILD)/ffbuild/config.mak $(FFMPEGFILES)
	$(MAKE) -C $(FFBUILD) VPATH=
	$(MAKE) -C $(FFBUILD) VPATH= install

$(wordlist 2,$(words $(FFMPEGLIBS)),$(FFMPEGLIBS)): $(firstword $(FFMPEGLIBS))
	@:

#---------------------------------------------------------------------------------
# the channel forwarder in extras/
forwarder:
	$(MAKE) -C extras/forwarder

#---------------------------------------------------------------------------------
test:
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile


clean:
	@echo clean ...
	rm -f $(BUILD)/*.d $(BUILD)/*.h $(BUILD)/*.ii $(BUILD)/*.lst $(BUILD)/*.map \
	$(BUILD)/*.o $(BUILD)/*.s $(BUILD)/*.mo
	@rm -fr $(OUTPUT).elf $(OUTPUT).dol
	rm -rf $(EXTPREFIX) $(EXTBUILD)
	$(MAKE) -C source/mplayer -f Makefile wiiclean
	$(MAKE) -C extras/forwarder clean

#---------------------------------------------------------------------------------
run:
	wiiload $(OUTPUT).dol

#---------------------------------------------------------------------------------
reload:
	wiiload -r $(OUTPUT).dol

#---------------------------------------------------------------------------------
else

DEPENDS	:=	$(OFILES:.o=.d)

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------
$(OUTPUT).dol: $(OUTPUT).elf
# not devkitPro's %.elf rule: it links $^, which would put LINKDEPS ahead of LIBS
$(OUTPUT).elf: $(OFILES) $(LINKDEPS)
	$(SILENTMSG) linking ... $(notdir $@)
	$(ADD_COMPILE_COMMAND) end
	$(SILENTCMD)$(LD) $(OFILES) $(LDFLAGS) $(LIBPATHS) $(LIBS) -o $@

# the .d files name these headers by absolute path, which make doesn't tie to
# the bin2o rules below, so a changed file's size would never reach the code
$(OFILES_SOURCES) : $(HFILES)

#---------------------------------------------------------------------------------
# This rule links in binary data with .ttf, .lang, .png, and .jpg extensions
#---------------------------------------------------------------------------------
%.ttf.o %_ttf.h : %.ttf
	@echo $(notdir $<)
	$(bin2o)

# The language files are compiled to GNU gettext message catalogs (.mo), which
# GuiTextTranslator reads where they lie. Needs msgfmt (GNU gettext).
.SECONDARY: $(filter %.mo,$(BINFILES))

%.mo : %.lang
	@echo msgfmt $(notdir $<)
	@command -v msgfmt >/dev/null 2>&1 || { echo "msgfmt (GNU gettext) is required to build the language files"; exit 1; }
	@{ grep -q 'charset=' $< || printf 'msgid ""\nmsgstr "Content-Type: text/plain; charset=UTF-8\\n"\n\n'; tr -d '\r' < $<; } | msgfmt --no-hash -o $@ -

%.mo.o %_mo.h : %.mo
	@echo $(notdir $<)
	$(bin2o)

%.png.o %_png.h : %.png
	@echo $(notdir $<)
	$(bin2o)

%.jpg.o %_jpg.h : %.jpg
	@echo $(notdir $<)
	$(bin2o)

-include $(DEPENDS)

#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------
