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

ifeq ($(XCAM_MODEL), XHB1)
USE_DEWARP = yes
CFLAGS += -DS5L
endif

ifeq ($(XCAM_MODEL), SCHC2)
USE_DEWARP = yes
endif
ifeq ($(XCAM_MODEL), XHC3)
USE_DEWARP = yes
CFLAGS += -DS2L35M
endif

include ${RDK_PROJECT_ROOT_PATH}/utility/AppsRule.mak

PROJ_INSTALL := ${RDK_SDROOT}

CFLAGS  += -I$(RDK_PROJECT_ROOT_PATH)/camera-hal/streamer
CFLAGS  += -I$(RDK_PROJECT_ROOT_PATH)/camera-hal/streamer/xBroker
CFLAGS  += -I${RDK_PROJECT_ROOT_PATH}/camera-hal/streamer/xaudio
CFLAGS  += -I$(RDK_PROJECT_ROOT_PATH)/camera-hal/streamer/xBroker/xConsumer
CFLAGS  += -I$(RDK_PROJECT_ROOT_PATH)/sdk/fsroot/src/amba/prebuild/third-party/armv7-a-hf/alsa-lib/include/
CFLAGS  += -g -std=c++11
CFLAGS  += -Wno-error
CFLAGS	+= -g -pthread
CFLAGS  += -fpermissive
CFLAGS  += -DOPTIMIZED_PARSER

INSTALL = install
RM = rm

SRCS := $(RDK_PROJECT_ROOT_PATH)/camera-hal/streamer/xBroker/xStreamerAgent.cpp
SRCS += xStreamerConsumer.cpp
OBJS := $(SRCS:.cpp=.o)

LIBS = libstreamerconsumer.so
RELEASE_TARGET = libstreamerconsumer.so.0.0
DEBUG_TARGET = libstreamerconsumer_debug.so.0.0

LDFLAGS := -shared -Wl,-soname,$(RELEASE_TARGET)
LDFLAGS += -L$(RDK_PROJECT_ROOT_PATH)/opensource/lib -lcurl -lz
LDFLAGS += -L$(PROJ_ROOT)/vendor/img/fs/shadow_root/usr/lib -lstreamerhal

all: clean $(LIBS) $(DEBUG_TARGET) install

$(OBJS): %.o: %.cpp
	$(CXX) -c $(CFLAGS) $< -o $@

$(LIBS): $(OBJS)
	@if [ ! -d "lib" ]; then \
		mkdir lib; \
	fi
	$(CXX) $(LDFLAGS) -o lib/$(RELEASE_TARGET) $^
	$(STRIP) lib/$(RELEASE_TARGET)
	ln -sf $(RELEASE_TARGET) lib/$(LIBS)

$(DEBUG_TARGET): $(OBJS)
	@if [ ! -d "lib" ]; then \
		mkdir lib; \
	fi
	$(CXX) $(LDFLAGS) -o lib/$(DEBUG_TARGET) $^

%.o:%.cpp
	$(CXX) -c $< $(CFLAGS)  -o $@  # -Wall -Wno-error

install:
	$(INSTALL) -D lib/$(RELEASE_TARGET) $(PROJ_INSTALL)/usr/lib/$(RELEASE_TARGET)
	$(INSTALL) -D lib/$(LIBS) $(PROJ_INSTALL)/usr/lib/$(LIBS)
	$(PLATFORM_BREAKPAD_BINARY) lib/$(DEBUG_TARGET) > lib/$(RELEASE_TARGET).sym
	sed -i "1s/$(DEBUG_TARGET)/$(RELEASE_TARGET)/" lib/$(RELEASE_TARGET).sym
	mv -f lib/$(RELEASE_TARGET).sym  $(PLATFORM_SYMBOL_PATH)
	echo "xStreamer Consumer debug symbol created for $(RELEASE_TARGET)"

uninstall:
	$(RM) -f $(PROJ_INSTALL)/usr/lib/$(RELEASE_TARGET)
	$(RM) -f $(PROJ_INSTALL)/usr/lib/$(DEBUG_TARGET)
	$(RM) -f $(PROJ_INSTALL)/usr/lib/$(LIBS)

clean: uninstall
	$(RM) -rf *.o lib *~
