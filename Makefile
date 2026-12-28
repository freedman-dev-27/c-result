CC := clang

BUILD_ROOT := build
DEBUG := $(BUILD_ROOT)/debug/test_result
SANITIZED := $(BUILD_ROOT)/sanitize/test_result
RELEASE := $(BUILD_ROOT)/release/test_result

.PHONY: all test sanitize release clean

all: $(DEBUG)

test: $(DEBUG)
	./$<

sanitize: $(SANITIZED)
	./$<

release: $(RELEASE)

clean:
	rm -rf $(BUILD_ROOT)

# Each executable gets its own compiler flags.
$(DEBUG): MODE_FLAGS := -g -O0
$(SANITIZED): MODE_FLAGS := -g -O1 -fsanitize=address,undefined \
                            -fno-omit-frame-pointer -fno-sanitize-recover=all
$(RELEASE): MODE_FLAGS := -O2 -DNDEBUG

# The test source includes the entire library. Compile and link in one step.
$(DEBUG) $(SANITIZED) $(RELEASE): tests/test_result.c include/result.h compile_flags.txt Makefile
	mkdir -p $(@D)
	$(CC) @compile_flags.txt $(CFLAGS) $(MODE_FLAGS) $< $(LDFLAGS) -o $@
