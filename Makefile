CXX ?= g++

EXTRA_FLAGS =
LUA_PKG ?= $(shell pkg-config --exists 'lua5.4 >= 5.4' && echo lua5.4 || echo lua)

ifeq ($(CXX),g++)
    EXTRA_FLAGS += -fno-gnu-unique
endif

.PHONY: all clean

all:
	$(CXX) -shared -fPIC $(EXTRA_FLAGS) main.cpp Config.cpp Icons.cpp AltTab.cpp -o hypralttab.so -g \
		`pkg-config --cflags pixman-1 libdrm hyprland pangocairo libinput libudev wayland-server xkbcommon '$(LUA_PKG) >= 5.4'` \
		-std=c++2b -Wno-narrowing

clean:
	rm -f ./hypralttab.so
