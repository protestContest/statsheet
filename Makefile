NAME := statsheet

# ROM strings (see tools/romfix)
GAME_TITLE := STATSHEET
GAME_CODE := ZACK

DEFINES :=
LIBS :=

CC := arm-none-eabi-gcc
OBJDUMP := arm-none-eabi-objdump
OBJCOPY := arm-none-eabi-objcopy

INC_DIR := inc
SRC_DIR := src
RES_DIR := res
BUILD_DIR := build
DIST_DIR := dist

ELF := $(BUILD_DIR)/$(NAME).elf
DUMP := $(BUILD_DIR)/$(NAME).dump
ROM := $(DIST_DIR)/$(NAME).gba
MAP := $(BUILD_DIR)/$(NAME).map
ROMFIX := tools/romfix/romfix
RMAKE := tools/rmake/rmake

RES_MANIFEST := res/Manifest.txt

SRC_S := $(wildcard $(SRC_DIR)/*.s $(SRC_DIR)/**/*.s)
SRC_C := $(wildcard $(SRC_DIR)/*.c $(SRC_DIR)/**/*.c)
# card files live in category/level subfolders (res/Items/Weapons, res/Spells/3);
# glob both the folder level and one deeper so a card edit retriggers the repack
RES_R := $(wildcard $(RES_DIR)/*) \
	$(wildcard $(RES_DIR)/Spells/*) $(wildcard $(RES_DIR)/Spells/*/*) \
	$(wildcard $(RES_DIR)/Features/*) $(wildcard $(RES_DIR)/Features/*/*) \
	$(wildcard $(RES_DIR)/Effects/*) $(wildcard $(RES_DIR)/Effects/*/*) \
	$(wildcard $(RES_DIR)/Items/*) $(wildcard $(RES_DIR)/Items/*/*)

DEFINES += -D__GBA__ -DDEBUG
ARCH := -mcpu=arm7tdmi -mtune=arm7tdmi

IFLAGS := -I$(INC_DIR) -include prefix.h
WFLAGS := -Wall -Wextra -Werror -Wno-multichar -Wno-unused-parameter -Wno-main -Wno-stringop-overread -Wno-unused-value

ASFLAGS += -x assembler-with-cpp $(DEFINES) $(ARCH) -mthumb -mthumb-interwork -ffunction-sections -fdata-sections
CFLAGS += -std=c99 $(WFLAGS) $(DEFINES) $(ARCH) -mthumb -mthumb-interwork $(IFLAGS) -O3 -ffunction-sections -fdata-sections
LDFLAGS := -mthumb -mthumb-interwork -Wl,-Map,$(MAP) -Wl,--gc-sections -specs=nano.specs -T $(SRC_DIR)/sys/gba_cart.ld -Wl,--start-group $(LIBS) -Wl,--end-group

OBJS := \
	$(patsubst $(SRC_DIR)/%.s,$(BUILD_DIR)/%.s.o,$(SRC_S)) \
	$(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.c.o,$(SRC_C)) \
	$(BUILD_DIR)/Resources.o

DEPS := $(OBJS:.o=.d)

.PHONY: all clean dump run test emu FORCE
.DELETE_ON_ERROR:

all: $(ROM)

$(BUILD_DIR)/%.s.o: $(SRC_DIR)/%.s
	@echo "  AS      $<"
	@mkdir -p $(@D)
	@$(CC) $(ASFLAGS) -MMD -MP -c -o $@ $<

$(BUILD_DIR)/%.c.o: $(SRC_DIR)/%.c
	@echo "  CC      $<"
	@mkdir -p $(@D)
	@$(CC) $(CFLAGS) -MMD -MP -c -o $@ $<

$(BUILD_DIR)/Resources: $(RMAKE) $(RES_MANIFEST) $(RES_R)
	@echo "  RMAKE   $(RES_MANIFEST)"
	@mkdir -p $(@D)
	@python3 tools/lintcards.py
	@$(RMAKE) $(RES_MANIFEST) -s $(BUILD_DIR)/card-sizes.txt > $@

# the card stack-effect linter (the build runs it too)
.PHONY: lint
lint:
	python3 tools/lintcards.py

$(BUILD_DIR)/Resources.o: $(BUILD_DIR)/Resources
	@echo "  OBJCOPY $<"
	@mkdir -p $(@D)
	@$(OBJCOPY) -I binary -O elf32-littlearm --rename-section .data=.res $< $@
	@$(OBJCOPY) --redefine-sym _binary_$(BUILD_DIR)_Resources_start=__Resources__ $@ $@

$(ROMFIX):
	@make -C tools/romfix

$(RMAKE): FORCE
	@make -C tools/rmake rmake

$(ELF): $(OBJS)
	@echo "  LD      $@"
	@mkdir -p $(@D)
	@$(CC) -o $@ $(OBJS) $(LDFLAGS)

$(ROM): $(ELF) $(ROMFIX)
	@echo "  OBJCOPY $<"
	@mkdir -p $(@D)
	@$(OBJCOPY) -O binary $< $@
	@echo "  ROMFIX  $@"
	@$(ROMFIX) $@ -t $(GAME_TITLE) -c $(GAME_CODE)
	@cp res/symbols.txt $(DIST_DIR)/$(NAME).symbols  # Statpack packs sideloads against it
	@cp res/Stats.txt $(DIST_DIR)/$(NAME).stats  # and computes stats with its formulas

$(DUMP): $(ELF)
	@echo "  OBJDUMP $@"
	@$(OBJDUMP) -h -C -S $< > $@

dump: $(DUMP)

clean:
	@echo "  CLEAN   $(BUILD_DIR) $(DIST_DIR)"
	@rm -rf $(BUILD_DIR) $(DIST_DIR)
	@make -C tools/romfix clean
	@make -C tools/rmake clean

# the engine test harness: a 32-bit ARM Linux build of the engine core, run in a
# container (test/Dockerfile); TESTS="name ..." runs a subset
TEST_IMAGE := statsheet-test
test: $(BUILD_DIR)/Resources
	@mkdir -p $(BUILD_DIR)/test
	@mkdir -p $(DIST_DIR)/saves  # the starter saves (test/tests/savesize.c)
	@$(RMAKE) -c res/Features/lucky.txt res/symbols.txt > $(BUILD_DIR)/test/tag-lucky.bin
	@$(RMAKE) -c test/cards/resistance-fire.txt res/symbols.txt > $(BUILD_DIR)/test/tag-resistance-fire.bin
	@$(RMAKE) -c test/cards/list-state.txt res/symbols.txt > $(BUILD_DIR)/test/tag-list-state.bin
	@$(RMAKE) -c test/cards/veto-roll.txt res/symbols.txt > $(BUILD_DIR)/test/tag-veto-roll.bin
	@$(RMAKE) -c test/cards/roll-noter.txt res/symbols.txt > $(BUILD_DIR)/test/tag-roll-noter.bin
	@$(RMAKE) -c test/cards/pool-after-add.txt res/symbols.txt > $(BUILD_DIR)/test/tag-pool-after-add.bin
	@$(RMAKE) -c test/cards/use-twice.txt res/symbols.txt > $(BUILD_DIR)/test/tag-use-twice.bin
	@$(RMAKE) -c test/cards/turn-pool.txt res/symbols.txt > $(BUILD_DIR)/test/tag-turn-pool.bin
	@$(RMAKE) -c test/cards/remover.txt res/symbols.txt > $(BUILD_DIR)/test/tag-remover.bin
	@$(RMAKE) -c test/cards/sideload.txt res/symbols.txt > $(BUILD_DIR)/test/tag-sideload.bin
	@$(RMAKE) -c test/cards/verdict-probe.txt res/symbols.txt > $(BUILD_DIR)/test/tag-verdict-probe.bin
	@$(RMAKE) -c test/cards/materials.txt res/symbols.txt > $(BUILD_DIR)/test/tag-materials.bin
	@$(RMAKE) -c test/cards/turn-ender.txt res/symbols.txt > $(BUILD_DIR)/test/tag-turn-ender.bin
	@$(RMAKE) -c test/cards/context-probe.txt res/symbols.txt > $(BUILD_DIR)/test/tag-context-probe.bin
	@$(RMAKE) -c test/cards/guard-offer.txt res/symbols.txt > $(BUILD_DIR)/test/tag-guard-offer.bin
	@$(RMAKE) -c test/cards/messenger.txt res/symbols.txt > $(BUILD_DIR)/test/tag-messenger.bin
	@$(RMAKE) -c test/cards/level-rower.txt res/symbols.txt > $(BUILD_DIR)/test/tag-level-rower.bin
	@$(RMAKE) -c test/cards/timed-effect.txt res/symbols.txt > $(BUILD_DIR)/test/tag-timed-effect.bin
	@$(RMAKE) -c test/cards/save-probe.txt res/symbols.txt > $(BUILD_DIR)/test/tag-save-probe.bin
	@docker image inspect $(TEST_IMAGE) >/dev/null 2>&1 || \
		docker build -q --platform linux/arm/v7 -t $(TEST_IMAGE) test >/dev/null
	@docker run --rm --platform linux/arm/v7 -e VERBOSE=$(VERBOSE) \
		-v "$(CURDIR)":/src -w /src $(TEST_IMAGE) \
		make -s -f test/Makefile TESTS="$(TESTS)"
	@python3 tools/lintcards.py
	@python3 tools/cardcheck.py
	@python3 tools/savecheck.py

# a scripted emulator session: mGBA's headless frontend (test/emu/Dockerfile)
# runs the ROM under test/emu/sessions/$(SESSION).lua, with fresh save memory
# (the starter session loads a starter save; the sideload one sideloads),
# and writes its screenshots, log and a contact sheet of the screenshots
# (sheet.png) to build/emu/$(SESSION)/
EMU_IMAGE := statsheet-emu
SESSION ?= boot
emu: $(ROM)
	@docker image inspect $(EMU_IMAGE) >/dev/null 2>&1 || \
		docker build -q -t $(EMU_IMAGE) test/emu >/dev/null
	@rm -rf $(BUILD_DIR)/emu/$(SESSION) && mkdir -p $(BUILD_DIR)/emu/$(SESSION)
	@if [ "$(SESSION)" = sideload ]; then \
		$(RMAKE) -c test/cards/sideload.txt res/symbols.txt > $(BUILD_DIR)/emu/sideload/cards.bin && \
		python3 tools/sideload.py $(ROM) $(BUILD_DIR)/emu/sideload/statsheet.gba $(BUILD_DIR)/emu/sideload/cards.bin; \
	else cp $(ROM) $(BUILD_DIR)/emu/$(SESSION)/statsheet.gba; fi
	@if [ "$(SESSION)" = starter ]; then cp "$(DIST_DIR)/saves/Wizard 20.sav" $(BUILD_DIR)/emu/starter/statsheet.sav; fi
	@docker run --rm -e EMU_OUT=/src/$(BUILD_DIR)/emu/$(SESSION) -v "$(CURDIR)":/src -w /src \
		$(EMU_IMAGE) timeout 120 mgba-headless -l 15 \
		--script test/emu/session.lua --script test/emu/sessions/$(SESSION).lua \
		$(BUILD_DIR)/emu/$(SESSION)/statsheet.gba 2>&1 | grep -v "GBA BIOS" \
		| tee $(BUILD_DIR)/emu/$(SESSION)/log.txt
	@python3 test/emu/sheet.py $(BUILD_DIR)/emu/$(SESSION)

run: $(ROM)
	@echo "  RUN     $<"
	@open $(ROM)

-include $(DEPS)
