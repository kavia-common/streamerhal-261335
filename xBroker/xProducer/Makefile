##########################################################################
# Copyright 2020 Comcast Cable Communications Management, LLC
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# SPDX-License-Identifier: Apache-2.0
##########################################################################



XFINITY_SUPPORT := yes
SUPPORT_MXML = yes

USE_TELEMETRY_2 = yes

ifeq ($(XCAM_MODEL), XHB1)
USE_DEWARP = yes
CFLAGS += -DS5L
endif
ifeq ($(XCAM_MODEL), XHC3)
USE_DEWARP = yes
CFLAGS += -DS2L35M
endif
USE_CONFIGUTILS = yes
USE_MISC = yes

ifeq ($(XCAM_MODEL), SCHC2)
USE_DEWARP = yes
endif


include ${RDK_PROJECT_ROOT_PATH}/utility/AppsRule.mak
ifeq ($(XCAM_MODEL), SERXW3)
CFLAGS += -DS2L
endif
ifeq ($(XCAM_MODEL), SCHC2)
CFLAGS += -DS3L
endif
CFLAGS  += -I$(RDK_PROJECT_ROOT_PATH)/camera-hal/streamer/
CFLAGS  += -I${RDK_PROJECT_ROOT_PATH}/camera-hal/streamer/xBroker/
CFLAGS  += -I${RDK_PROJECT_ROOT_PATH}/camera-hal/streamer/xBroker/xProducer/include
CFLAGS  += -I${RDK_PROJECT_ROOT_PATH}/camera-hal/streamer/xaudio
CFLAGS  += -g -std=c++11
CFLAGS  += -Wno-error
CFLAGS	+= -pthread
CFLAGS  += -fpermissive
CFLAGS  += -DOPTIMIZED_PARSER
CFLAGS  += -I$(RDK_PROJECT_ROOT_PATH)/sdk/fsroot/src/amba/prebuild/third-party/armv7-a-hf/alsa-lib/include/
MAC_SHARED  = -flat_namespace -bundle -undefined suppress
CFLAGS  += -I${RDK_PROJECT_ROOT_PATH}/rdklogger/include
LIBFLAGS += -Wl,-rpath-link=$(PROJ_ROOT)/vendor/img/fs/shadow_root/usr/lib
LIBFLAGS += -L$(RDK_PROJECT_ROOT_PATH)/sdk/fsroot/ramdisk/usr/lib -lmongoose
LIBFLAGS += -D_POSIX_SOURCE -D_BSD_SOURCE  -Wl,--no-as-needed

SRCS := src/xStreamerProducer.cpp ../xStreamerAgent.cpp
OBJS2 := $(SRCS:.cpp=.o)


LIBS = libstreamerproducer.so
RELEASE_TARGET = libstreamerproducer.so.0.0
DEBUG_TARGET = libstreamerproducer_debug.so.0.0

LDFLAGS = -shared -Wl,-soname,$(RELEASE_TARGET)
LDFLAGS += -L$(PROJ_ROOT)/vendor/img/fs/shadow_root/usr/lib -lstreamerhal
LDFLAGS += -L$(RDK_PROJECT_ROOT_PATH)/camera-hal/streamer/xaudio -lxaudioapi

all: clean $(LIBS) $(DEBUG_TARGET) install

$(OBJS2): %.o: %.cpp
	$(CXX) -c $(CFLAGS) $< -o $@

$(LIBS): $(OBJS2)
	@if [ ! -d "lib" ]; then \
		mkdir lib; \
	fi
	$(CXX) $(LDFLAGS) -o lib/$(RELEASE_TARGET) $^
	$(STRIP) lib/$(RELEASE_TARGET)
	ln -sf $(RELEASE_TARGET) lib/$(LIBS)

$(DEBUG_TARGET): $(OBJS2)
	@if [ ! -d "lib" ]; then \
		mkdir lib; \
	fi
	$(CXX) $(LDFLAGS) -o lib/$(DEBUG_TARGET) $^

install:
	$(PLATFORM_BREAKPAD_BINARY) lib/$(DEBUG_TARGET) > lib/$(RELEASE_TARGET).sym
	sed -i "1s/$(DEBUG_TARGET)/$(RELEASE_TARGET)/" lib/$(RELEASE_TARGET).sym
	mv -f lib/$(RELEASE_TARGET).sym  $(PLATFORM_SYMBOL_PATH)
	echo "xStreamer Producer debug symbol created for $(RELEASE_TARGET)"

uninstall:
	$(RM) -f $(PROJ_INSTALL)/usr/lib/$(RELEASE_TARGET)
	$(RM) -f $(PROJ_INSTALL)/usr/lib/$(DEBUG_TARGET)
	$(RM) -f $(PROJ_INSTALL)/usr/lib/$(LIBS)

clean: uninstall
	$(RM) -rf *.o lib *~ $(OBJS2)

