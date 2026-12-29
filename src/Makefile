# Builds the small helper programs. Easiest: run natively on the phone
#   (apk add build-base linux-headers), or cross-compile with CC=...
CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra
OUT ?= ../build/out
all: $(OUT)/avicii-bt $(OUT)/libavicii-faccess.so $(OUT)/libavicii-glfinish.so $(OUT)/libavicii-fastrpc-tolk.so
$(OUT):
	mkdir -p $@
$(OUT)/avicii-bt: avicii-bt.c | $(OUT)
	$(CC) $(CFLAGS) $(LDFLAGS) -static -o $@ $<
$(OUT)/libavicii-faccess.so: faccess.c | $(OUT)
	$(CC) $(CFLAGS) $(LDFLAGS) -shared -fPIC -o $@ $<
$(OUT)/libavicii-glfinish.so: glfinish.c | $(OUT)
	$(CC) $(CFLAGS) $(LDFLAGS) -shared -fPIC -o $@ $<
$(OUT)/libavicii-fastrpc-tolk.so: fastrpc-tolk.c | $(OUT)
	$(CC) $(CFLAGS) $(LDFLAGS) -shared -fPIC -o $@ $<
clean:
	rm -rf $(OUT)
.PHONY: all clean
