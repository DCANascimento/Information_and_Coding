CXX ?= c++
CXXFLAGS ?= -O3 -march=native -flto -std=c++20 -Wall -Wextra -Wpedantic -pthread
LDFLAGS ?= -flto -pthread

.PHONY: all clean img_lossless_enc img_lossless_dec

all: img img_lossless_enc img_lossless_dec

# A aplicação está em main.cpp; o codec e as transformações estão separados.
SOURCES = scr/main.cpp scr/codec.cpp scr/image_format.cpp scr/predictor.cpp scr/rice.cpp scr/zigzag.cpp
HEADERS = scr/codec.hpp scr/image_format.hpp scr/predictor.hpp scr/rice.hpp scr/zigzag.hpp

img: $(SOURCES) $(HEADERS)
	$(CXX) $(CXXFLAGS) -o $@ $(SOURCES) $(LDFLAGS)

img_lossless_enc: img
	ln -sf img $@

img_lossless_dec: img
	ln -sf img $@

clean:
	rm -f img img_lossless_enc img_lossless_dec
