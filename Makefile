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

test: build/test build/test-scalar build/test-rect
	./build/test-rect
	./build/test
	./build/test-scalar

build/a7z-yolo26s-rect: src/main.cpp $(wildcard src/*.hpp) | build
	$(CXX) $(CPPFLAGS) $(FLAGS) $(CXXFLAGS) -DA7Z_RECT -I"$(VIP_INCLUDE)" $(GST_CFLAGS) $< -o $@ \
	  $(LDFLAGS) -L"$(VIP_LIB)" -lNBGlinker -lVIPhal $(GST_LIBS) $(LDLIBS)

build/test-rect: tests/test.cpp src/detection.hpp src/pipeline.hpp | build
	$(CXX) $(CPPFLAGS) $(FLAGS) $(CXXFLAGS) -DA7Z_RECT $< -o $@

# Optional A733 streaming path. Keep vendor OpenCV's ABI local to this binary.
.PHONY: stream
stream: build/a7z-encode build/a7z-publish

build/hevc.o: stream/hevc.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -O3 -Wall -Wextra -c $< -o $@

build/a7z-encode: stream/producer.cpp build/hevc.o $(wildcard stream/*.hpp src/*.hpp) | build
	@test -f "$(CV)/include/opencv4/opencv2/imgproc.hpp" || { echo 'Set CV to the vendor OpenCV 4.9 root'; exit 1; }
	$(CXX) $(CPPFLAGS) $(FLAGS) $(CXXFLAGS) -DA7Z_RECT -D_GLIBCXX_USE_CXX11_ABI=0 \
	  -I"$(VIP_INCLUDE)" -isystem "$(CV)/include/opencv4" $(GST_CFLAGS) $< build/hevc.o -o $@ \
	  $(LDFLAGS) -L"$(VIP_LIB)" -lNBGlinker -lVIPhal $(GST_LIBS) -L"$(CV)/lib" \
	  -L"$(CV)/lib/opencv4/3rdparty" -lopencv_imgproc -lopencv_core -ltegra_hal -littnotify \
	  -lzlib -ldl -pthread -lm -l:libyuv.so.0 -lvencoder -lMemAdapter -lVE -lcdc_base $(LDLIBS)

build/a7z-publish: stream/publish.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -O3 -Wall -Wextra $< -o $@ $(LDFLAGS) -lavformat -lavcodec -lavutil
