#include "UdpManager.h"
#include <cstdio>
struct H : UdpConnectionHandler {
    void OnRoutePacket(UdpConnection *, const uint8_t *d, int n) override { std::printf("route %d first %02x\n", n, d[0]); }
};
int main()
{
    UdpManagerParams p;
    p.sendDisabled = true;
    UdpManager mgr(p);
    UdpConnection *c = mgr.EstablishConnection("127.0.0.1", 9);
    H h; c->SetHandler(&h);
    UdpConnectionConfig cfg;
    cfg.crcBytes = 0;
    cfg.encryptMethod[0] = cEncryptMethodUserSupplied2;
    cfg.encryptMethod[1] = cEncryptMethodXor;
    cfg.encryptCode = 0x12345678;
    c->ForceConnected(cfg);
    uint8_t pkt[2] = {1, 2};
    std::vector<uint8_t> wire;
    UdpCodec::encode(cfg, pkt, 2, wire);
    std::printf("wire %zu\n", wire.size());
    c->ProcessRawPacket(wire.data(), (int)wire.size());
    std::printf("processed\n");
    return 0;
}
