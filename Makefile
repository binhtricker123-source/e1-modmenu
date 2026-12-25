# Build on macOS with Xcode, or Theos. Produces libELMenu.dylib (arm64).
SDK := $(shell xcrun --sdk iphoneos --show-sdk-path)
CXX := clang++
CXXFLAGS := -arch arm64 -isysroot $(SDK) -miphoneos-version-min=15.0 \
            -std=c++17 -O2 -fobjc-arc -Wall
LDFLAGS := -dynamiclib -framework UIKit -framework QuartzCore -framework Foundation
SRC := src/ModMenu.mm src/Hooks.cpp src/Il2Cpp.cpp src/Provider.cpp
libELMenu.dylib: $(SRC)
	$(CXX) $(CXXFLAGS) $(SRC) $(LDFLAGS) -o $@
	@echo "Inject into IPA: copy to Payload/EvilLands.app/Frameworks/,"
	@echo "add LC_LOAD_DYLIB with insert_dylib/optool, then re-sign."
clean:
	rm -f libELMenu.dylib
