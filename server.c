#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <enet/enet.h>

volatile sig_atomic_t interrupted = 0;

void handle_sigint(int sig) {
    interrupted = 1;
}

void app_setup(void);
int app_on_connect(long id, char *address);
void app_on_disconnect(long id, char *address);
int app_on_message(long id, unsigned char *msg, size_t len);
int app_on_periodic(void);
void app_teardown(void);

#define MAX_CONNECTIONS 64
#define ADDRESS_BUFSIZE 64
#define SERVICE_TIMEOUT 1000
#define SERVER_PORT 9912

struct conn {
    long id;
    ENetPeer *peer;
    char address[ADDRESS_BUFSIZE];
    int port;
};

struct conn_buffer {
    struct conn *buf;
    size_t max;
    size_t count;
};

void app_setup(void);

ENetHost *host = NULL;
struct conn_buffer connections;

void send_message_to(long id, unsigned char *msg, size_t len) {
    for (int i = 0; i < connections.count; i++) {
        struct conn *conn = &connections.buf[i];
        if (conn->id == id) {
            ENetPacket *packet = enet_packet_create(msg, len, ENET_PACKET_FLAG_RELIABLE);
            enet_peer_send(conn->peer, 0, packet);
            break;
        }
    }
}

void send_message_to_all(unsigned char *msg, size_t len) {
    ENetPacket *packet = enet_packet_create(msg, len, ENET_PACKET_FLAG_RELIABLE);
    for (int i = 0; i < connections.count; i++) {
        struct conn *conn = &connections.buf[i];
        enet_peer_send(conn->peer, 0, packet);
    }
}

void send_message_to_almost_all(long id, unsigned char *msg, size_t len) {
    ENetPacket *packet = enet_packet_create(msg, len, ENET_PACKET_FLAG_RELIABLE);
    for (int i = 0; i < connections.count; i++) {
        struct conn *conn = &connections.buf[i];
        if (conn->id != id) enet_peer_send(conn->peer, 0, packet);
    }
}

void disconnect_by_id(long id) {
    for (int i = 0; i < connections.count; i++) {
        struct conn *conn = &connections.buf[i];
        if (conn->id == id) {
            enet_peer_disconnect(conn->peer, 0);
            break;
        }
    }
}

int setup_enet(int port, ENetHost **host) {
    int e = enet_initialize();
    if (e) { fprintf(stderr, "enet_initialize: failed\n"); return -1; }

    ENetAddress address;
    address.host = ENET_HOST_ANY;
    address.port = port;
    *host = enet_host_create(&address, MAX_CONNECTIONS, 2, 0, 0);
    if (*host == NULL) { fprintf(stderr, "enet_host_create: failed\n"); enet_deinitialize(); return -1; }

    return 0;
}


int main(int argc, char *argv[]) {
    printf("Installing SIGINT Handler\n");
    signal(SIGINT, handle_sigint);

    printf("Initializing ENet\n");
    int e = setup_enet(SERVER_PORT, &host); if (e) return -1;

    connections.buf = malloc(MAX_CONNECTIONS * sizeof (struct conn));
    connections.max = MAX_CONNECTIONS;
    connections.count = 0;
    size_t next_conn_id = 1;
    int strikes = 0;

    app_setup();

    printf("Entering Main Loop\n");
    while (!interrupted) {

        int r = app_on_periodic();
        if (r) goto shutdown;

        ENetEvent event;
        r = enet_host_service(host, &event, SERVICE_TIMEOUT);
        if (r > 0) {
            switch (event.type) {

                case ENET_EVENT_TYPE_CONNECT:
                    if (connections.count < connections.max) {
                        long id = next_conn_id++;
                        event.peer->data = (void*) id; // bogus
                        struct conn *conn = &connections.buf[connections.count++];
                        conn->id = id;
                        conn->peer = event.peer;
                        conn->port = event.peer->address.port;
                        strcpy(conn->address, "?");
                        enet_address_get_host_ip(&event.peer->address, conn->address, ADDRESS_BUFSIZE);
                        // store peer generate ID and notify app about it
                        int r = app_on_connect(id, conn->address);
                        if (r) {
                            enet_peer_reset(event.peer); // rejected for whatever reason by app
                            conn->peer = NULL;
                            connections.count--; // undo what we just did
                        }
                    }
                    else {
                        enet_peer_reset(event.peer);
                    }
                    break;

                case ENET_EVENT_TYPE_DISCONNECT: 
                    for (int i = 0; i < connections.count; i++) {
                        struct conn *conn = &connections.buf[i];
                        if (conn->peer == event.peer) {
                            struct conn copy = *conn;
                            for (int j = i; j < connections.count - 1; j++) { connections.buf[j] = connections.buf[j+1]; }
                            connections.count--;
                            // notify app about disconnected peer, past tense
                            app_on_disconnect(copy.id, copy.address);
                            break;
                        }
                    }
                    break;

                case ENET_EVENT_TYPE_RECEIVE: 
                    for (int i = 0; i < connections.count; i++) {
                        struct conn *conn = &connections.buf[i];
                        if (conn->peer == event.peer) {
                            unsigned char *msg = event.packet->data;
                            size_t len = event.packet->dataLength;
                            // notify app about message from this peer
                            int r = app_on_message(conn->id, msg, len);
                            enet_packet_destroy(event.packet);
                            if (r) interrupted = 1;
                            break;
                        }
                    }
                    break;

                default:
                    fprintf(stderr, "enet_host_service: event.type unknown (%d), strike %d\n", event.type, ++strikes);
                    if (strikes >= 3) goto shutdown;
            }
        }
        else if (r == 0) {
            /* nothing happened before timeout */
        }
        else if (r < 0) {
            fprintf(stderr, "enet_host_service: failed (%d), strike %d\n", r, ++strikes);
            if (strikes >= 3) goto shutdown;
        }

    }

shutdown:
    if (strikes >= 3) fprintf(stderr, "You're out!\n");
    app_teardown();
    enet_host_service(host, NULL, 0); /* give final messages a final chance */
    enet_host_destroy(host);
    enet_deinitialize();
    free(connections.buf);
    return 0;
}
