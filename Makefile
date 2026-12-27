CC := $(PS5_PAYLOAD_SDK)/bin/prospero-clang
CFLAGS := -O2 -Wall -Wextra

TARGET := eject_usb.elf
SRC := eject_usb.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f $(TARGET)
