#include <stdio.h>
#include <enet/enet.h>

static ENetHost *host = NULL;
static ENetPeer *peer = NULL;
static int status = 0; // 0 offline, 1 connecting, 2 online

static void shutdown_backend() {
    printf("Closing ENet\n");
    enet_host_destroy(host);
    enet_deinitialize();
}

static ENetHost *initialize_backend() {
    if (enet_initialize() != 0) {
        fprintf(stderr, "enet_initialize: failed\n");
        return NULL;
    }
    atexit(shutdown_backend);

    ENetHost *host = enet_host_create(NULL, 1, 2, 0, 0);
    if (host == NULL) {
        fprintf(stderr, "enet_host_create: failed\n");
        return NULL;
    }

    return host;
}

int net_connect(char *hostname, int port) {
    if (host == NULL) host = initialize_backend();
    if (host == NULL) return -1;
    if (peer) return -1;
    if (status > 0) return -1;
    
    ENetAddress address;
    enet_address_set_host(&address, hostname);
    address.port = port;
    peer = enet_host_connect(host, &address, 2, 0);
    if (peer == NULL) {
        fprintf(stderr, "enet_host_connect: failed\n");
        return -1;
    }
    status = 1;
    return 0;
}

void net_send(unsigned char *msg, size_t len) {
    if (peer == NULL) return;
    if (status != 2) return;
    ENetPacket *packet = enet_packet_create(msg, len, ENET_PACKET_FLAG_RELIABLE);
    enet_peer_send(peer, 0, packet);
}

void net_disconnect() {
    if (peer == NULL) return;
    if (status != 2) return;
    enet_peer_disconnect_now(peer, 0);
    peer = NULL;
    status = 0;
}

int net_poll(void (*on_connect)(void), void (*on_disconnect)(void), void (*on_message)(unsigned char *buf, size_t len), int timeout) {
    ENetEvent event;

    if (host == NULL) host = initialize_backend();
    if (host == NULL) return 0;

    int r = enet_host_service(host, &event, timeout);
    if (r == 0) return 0;
    if (r < 0) { fprintf(stderr, "enet_host_service: failed\n"); return 0; }

    switch (event.type) {
        case ENET_EVENT_TYPE_CONNECT:
            status = 2;
            if (on_connect) on_connect();
            break;
        case ENET_EVENT_TYPE_DISCONNECT:
            status = 0;
            peer = NULL;
            if (on_disconnect) on_disconnect();
            break;
        case ENET_EVENT_TYPE_RECEIVE:
            if (on_message) on_message(event.packet->data, event.packet->dataLength);
            enet_packet_destroy(event.packet);
            break;
        default:
            fprintf(stderr, "enet_host_service: unknown event type\n");
    }

    return 1;
}
