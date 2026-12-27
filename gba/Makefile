# apt install gcc-arm-none-eabi libnewlib-arm-none-eabi python3-numpy
CC := arm-none-eabi-gcc
CFLAGS := -mcpu=arm7tdmi -mthumb -mthumb-interwork -O2 -Wall -Wextra -ffreestanding -fno-strict-aliasing -mlong-calls $(EXTRA)
OBJ := $(addprefix build/,crt0.o main.o video.o audio.o assets.o)
lilly_n_flip.gba: build/game.elf header.py
	arm-none-eabi-objcopy -O binary $< $@
	python3 header.py $@
build/game.elf: $(OBJ) gba.ld
	$(CC) -mcpu=arm7tdmi -mthumb -mthumb-interwork -nostartfiles -T gba.ld $(OBJ) -lgcc -lc -lgcc -o $@
build/assets.c: gen.py ../legacy/source/main_win32.c
	python3 gen.py
build/%.o: %.c gba.h build/assets.c
	$(CC) $(CFLAGS) -c $< -o $@
build/assets.o: build/assets.c gba.h
	$(CC) $(CFLAGS) -I. -c $< -o $@
build/crt0.o: crt0.s
	@mkdir -p build
	$(CC) -mcpu=arm7tdmi -c $< -o $@
clean:
	rm -rf build lilly_n_flip.gba
