# Makefile for CH341 I2C LCD Driver
# Build with: make
# Clean with: make clean

CXX = g++
CXXFLAGS = -shared
LDFLAGS = -luser32

TARGET = CH341I2CHd44780.dll
SOURCE = CH341I2CHd44780.cpp

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SOURCE)
	$(CXX) $(CXXFLAGS) -o $@ $< $(LDFLAGS)

clean:
	rm -f $(TARGET)
