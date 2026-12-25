// Insert before main in a private v9 movie-native/runner.cpp. GPL-2.0-or-later.
unsigned char watchPC[0x100000] = {};
static std::ofstream hits;
static void setupWatch() {
    std::ifstream input("watch.txt");
    for (u32 pc; input >> std::hex >> pc; ) {
        if (ram(pc)) watchPC[(pc & 0x3fffff) >> 2] = 1;
    }
    hits.open("hits.txt");
}
void watchHit(u32 pc) {
    if (!armed) return;
    const auto &r = NDS_ARM9.R;
    if (pc >= 0x0207544c && pc <= 0x02075604 && r[0] != 0x02385f0c && r[0] != BT) return;
    hits << std::dec << currFrameCounter << ' ' << std::hex << pc << ' ' << r[14]
         << ' ' << read32(0x2385f10) << ' ' << read32(0x2385f0c);
    for (int i=0; i<14; ++i) hits << ' ' << r[i];
    hits << '\n';
}
