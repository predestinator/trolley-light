CXX ?= g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Werror -O1
PY ?= python3

test: build/test_trolley
	./build/test_trolley gate/vectors.json
	$(PY) -m pytest -q gate sim

build/test_trolley: test/test_trolley.cpp firmware/trolley_light/trolley.cpp firmware/trolley_light/trolley.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ test/test_trolley.cpp firmware/trolley_light/trolley.cpp

firmware:
	arduino-cli compile --fqbn esp32:esp32:esp32c3 firmware/trolley_light

demo:
	$(PY) sim/night.py
	$(PY) sim/approach.py

.PHONY: test firmware demo
