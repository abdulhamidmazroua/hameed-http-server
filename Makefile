TARGET = build/bin/out
GCCFLAGS = -Wall -Wextra -O2
SRC = $(wildcard src/*.c)
OBJ = $(patsubst src/%.c, build/obj/%.o, $(SRC));

default: $(TARGET)

$(TARGET): $(OBJ)
	gcc $(GCCFLAGS) -o $@ $^

build/obj/%.o: src/%.c
	gcc -c $< -o $@ -Iinclude

clean:
	rm -f ./build/bin/*
	rm -f ./build/obj/*