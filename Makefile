RAYLIB_VERSION = 6.0
RAYLIB_URL = https://github.com/raysan5/raylib.git

ENET_VERSION = v1.3.18
ENET_URL = https://github.com/lsalzman/enet.git

CPPFLAGS += -Iinclude

all: server chess codegen shadow

libraylib.a : raylib
	$(MAKE) -C raylib/src
	cp raylib/src/libraylib.a .

include/raylib.h : raylib
	cp raylib/src/raylib.h include/

raylib :
	git clone --depth=1 --branch=$(RAYLIB_VERSION) $(RAYLIB_URL) raylib

enet :
	git clone --depth=1 --branch=$(ENET_VERSION) $(ENET_URL) enet

libenet.a : enet
	cd enet && autoreconf -vfi && ./configure
	$(MAKE) -C enet
	cp enet/.libs/libenet.a .

server : server.c server_app.c include/chess.h chess.c clock.c enet libenet.a
	gcc -g -Iinclude -Ienet/include -Wall -o server server.c server_app.c chess.c clock.c libenet.a

chess : client.c chess_app.c chess.c util.c include/chess.h include/mouse.h include/hand.h include/raylib.h engulf.c libraylib.a libenet.a enet
	gcc -g -Iinclude -Ienet/include -o chess client.c chess_app.c chess.c util.c engulf.c libenet.a libraylib.a -lm -lX11

shadow : client.c shadow_app.c chess.c include/chess.h enet libenet.a
	gcc -g -Iinclude -Ienet/include -o shadow client.c shadow_app.c chess.c libenet.a

codegen : autotable.c
	gcc -g -o codegen autotable.c

clean :
	rm server chess codegen shadow
	rm -rf enet
	rm -rf raylib
	rm include/raylib.h
	rm libraylib.a
	rm libenet.a
