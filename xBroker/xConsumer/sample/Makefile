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
endif
ifeq ($(XCAM_MODEL), XHC3)
USE_DEWARP = yes
endif

ifeq ($(XCAM_MODEL), SCHC2)
USE_DEWARP = yes
endif

SUPPORT_MXML = yes
USE_CONFIGUTILS = yes
include ${RDK_PROJECT_ROOT_PATH}/utility/AppsRule.mak
PROJ_INSTALL := ${RDK_SDROOT}
CFLAGS  += -I$(RDK_PROJECT_ROOT_PATH)/camera-hal/streamer
CFLAGS  += -I$(RDK_PROJECT_ROOT_PATH)/camera-hal/streamer/xBroker
CFLAGS  += -I${RDK_PROJECT_ROOT_PATH}/camera-hal/streamer/xaudio
CFLAGS  += -I$(RDK_PROJECT_ROOT_PATH)/camera-hal/streamer/xBroker/xConsumer
CFLAGS  += -I$(RDK_PROJECT_ROOT_PATH)/sdk/fsroot/src/amba/prebuild/third-party/armv7-a-hf/alsa-lib/include/
CFLAGS  += -std=c++11
CFLAGS  += -Wno-error
CFLAGS	+= -g -pthread
CFLAGS  += -fpermissive
CFLAGS  += -DOPTIMIZED_PARSER
LIBFLAGS    += -Wl,-rpath-link=$(RDK_PROJECT_ROOT_PATH)/opensource/lib

LIBFLAGS    += -Wl,-rpath-link=$(PROJ_ROOT)/vendor/img/fs/shadow_root/usr/lib

LIBFLAGS    += -L$(RDK_PROJECT_ROOT_PATH)/camera-hal/streamer/xBroker/xConsumer/lib -lstreamerconsumer
MAC_SHARED  = -flat_namespace -bundle -undefined suppress

INSTALL = install
RM = rm

SRC1 += xstream_test_app.cpp
OBJ1 = $(SRC1:.cpp=.o)
TARGET1 = xstream_test

LDFLAGS += -L$(RDK_PROJECT_ROOT_PATH)/opensource/lib -lcurl -lz

all: clean  $(OBJ1) $(TARGET1) install

$(TARGET1): $(OBJ1)
	$(CXX) $(CFLAGS) -o $(@) $^  $(LIBFLAGS) #-Wall -Wno-error
	echo "$(LIBFLAGS)"

$(OBJ1): %.o:%.cpp
	$(CXX) -c  $(CFLAGS) $< -o $@  # -Wall -Wno-error

install:
	$(INSTALL) -D $(TARGET1) $(PROJ_INSTALL)/usr/local/bin/$(TARGET1)

uninstall:
	$(RM) -f $(PROJ_INSTALL)/usr/local/bin/$(TARGET1)

clean: uninstall
	$(RM) -rf *.o $(TARGET1)
