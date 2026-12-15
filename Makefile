CXX ?= c++
CXXFLAGS ?= -O3
FLAGS := -std=c++17 -Wall -Wextra -Wpedantic -Isrc
VIP_INCLUDE ?= /usr/local/include
VIP_LIB ?= /usr/local/lib
GST_CFLAGS ?= $(shell pkg-config --cflags gstreamer-app-1.0)
GST_LIBS ?= $(shell pkg-config --libs gstreamer-app-1.0)

.PHONY: all test
all: build/a7z-yolo26s

build:
	mkdir -p $@

build/a7z-yolo26s: src/main.cpp $(wildcard src/*.hpp) | build
	$(CXX) $(CPPFLAGS) $(FLAGS) $(CXXFLAGS) -I"$(VIP_INCLUDE)" $(GST_CFLAGS) $< -o $@ \
	  $(LDFLAGS) -L"$(VIP_LIB)" -lNBGlinker -lVIPhal $(GST_LIBS) $(LDLIBS)

build/test build/test-scalar: tests/test.cpp src/detection.hpp src/pipeline.hpp | build
	$(CXX) $(CPPFLAGS) $(FLAGS) $(CXXFLAGS) $(if $(findstring scalar,$@),-DA7Z_SCALAR) $< -o $@

test: build/test build/test-scalar
	./build/test
	./build/test-scalar

build/a7z-yolo26s-rect: src/main.cpp $(wildcard src/*.hpp) | build
	$(CXX) $(CPPFLAGS) $(FLAGS) $(CXXFLAGS) -DA7Z_RECT -I"$(VIP_INCLUDE)" $(GST_CFLAGS) $< -o $@ \
	  $(LDFLAGS) -L"$(VIP_LIB)" -lNBGlinker -lVIPhal $(GST_LIBS) $(LDLIBS)

build/test-rect: tests/test.cpp src/detection.hpp src/pipeline.hpp | build
	$(CXX) $(CPPFLAGS) $(FLAGS) $(CXXFLAGS) -DA7Z_RECT $< -o $@
