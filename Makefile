.PHONY: deps build run test clean
deps:
	sudo apt update && \
	sudo apt install -y \
	libsfml-dev \
	libxrandr-dev \
	libxcursor-dev \
	libxi-dev \
	libudev-dev \
	libfreetype-dev \
	libharfbuzz-dev \
	libgl1-mesa-dev \
	libegl1-mesa-dev
build:
	cmake --preset desktop --fresh
	cmake --build --preset desktop --parallel 4
run: build
	./build/desktop/space-cruise > /dev/null 2>&1 &
test:
	cmake --preset headless
	cmake --build --preset headless
	ctest --preset headless
clean:
	cmake -E rm -rf build
