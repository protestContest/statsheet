# Runs inside the test container (see the top-level `make test`).

MAKEFLAGS += --no-builtin-rules
.SUFFIXES:

CC := gcc
OBJCOPY := objcopy
BUILD := build/test

SKIP := src/main.c
KIT := canvas hashmap init input interrupt lzss math mem res str text time vec

SRCS := $(filter-out $(SKIP),$(wildcard src/*.c src/views/*.c)) \
	$(addprefix src/kit/,$(addsuffix .c,$(KIT))) \
	$(wildcard test/host/*.c) $(wildcard test/tests/*.c) test/harness.c

OBJS := $(patsubst %.c,$(BUILD)/%.o,$(SRCS)) $(BUILD)/Resources.o

CFLAGS := -std=gnu99 -O1 -g -Iinc -Itest -include prefix.h -D__TEST__ -DDEBUG \
	-Wall -Wno-multichar -Wno-unused-parameter -Wno-main -Wno-unused-value \
	-Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable \
	-fno-pie -marm
LDFLAGS := -no-pie -lm $(foreach f,RunConfirm RunButtons RunNumberPrompt RunKeyboard RunMultiChoose RunAbilityBumps Alert Run RunRollDialog,-Wl,--wrap=$(f)) -Wl,--defsym=__HEAP_START__=0x02000000 -Wl,--defsym=__HEAP_END__=0x02040000

.PHONY: run
run: $(BUILD)/runner
	@$(BUILD)/runner $(TESTS)

$(BUILD)/runner: $(OBJS)
	@$(CC) -o $@ $(OBJS) $(LDFLAGS)

$(BUILD)/%.o: %.c
	@mkdir -p $(@D)
	@$(CC) $(CFLAGS) -MMD -MP -c -o $@ $<

$(BUILD)/Resources.o: build/Resources
	@mkdir -p $(@D)
	@$(OBJCOPY) -I binary -O elf32-littlearm -B arm --set-section-alignment .data=4 $< $@
	@$(OBJCOPY) --redefine-sym _binary_build_Resources_start=__Resources__ $@ $@

-include $(OBJS:.o=.d)
