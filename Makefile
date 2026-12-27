CC := $(PS5_PAYLOAD_SDK)/bin/prospero-clang
CFLAGS := -O2 -Wall -Wextra -I$(PS5_PAYLOAD_SDK)/target/include
LDFLAGS := -L$(PS5_PAYLOAD_SDK)/target/lib -lSDL2 -lSceUserService -lScePad -lm

TARGET := eboot.bin
SRC := main.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

clean:
	rm -f $(TARGET)
