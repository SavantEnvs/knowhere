// Known-answer functional checks of the public knowhere API (the oracle behind mayhem/test.sh).
// Prints one "PASS <name>" / "FAIL <name>" line per check; test.sh counts them.
#include <cmath>
#include <cstdio>
#include <vector>

#include "harness_common.h"

static int g_pass = 0, g_fail = 0;
static void check(const char* name, bool ok) {
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    (ok ? g_pass : g_fail)++;
}

int main() {
    mh::InitKnowhere();
    // FLAT / L2: vector i = (i,0,0,0), i in [0,16). Query (5.2,0,0,0): nearest ids 5,6,4.
    {
        const int n = 16, d = 4;
        std::vector<float> base(n * d, 0.0f);
        for (int i = 0; i < n; i++) base[i * d] = static_cast<float>(i);
        auto idx = knowhere::IndexFactory::Instance().Create<knowhere::fp32>("FLAT", mh::Version()).value();
        knowhere::Json cfg;
        cfg["dim"] = d;
        cfg["metric_type"] = "L2";
        cfg["k"] = 3;
        check("flat_build", idx.Build(knowhere::GenDataSet(n, d, base.data()), cfg) == knowhere::Status::success);
        float qv[4] = {5.2f, 0, 0, 0};
        auto res = idx.Search(knowhere::GenDataSet(1, d, qv), cfg, nullptr);
        check("flat_search_ok", res.has_value());
        if (res.has_value()) {
            const int64_t* ids = res.value()->GetIds();
            const float* dist = res.value()->GetDistance();
            check("flat_l2_ids", ids[0] == 5 && ids[1] == 6 && ids[2] == 4);
            check("flat_l2_dist", std::fabs(dist[0] - 0.04f) < 1e-3f && std::fabs(dist[1] - 0.64f) < 1e-3f &&
                                       std::fabs(dist[2] - 1.44f) < 1e-3f);
        }
        knowhere::BinarySet bs;
        check("flat_serialize", idx.Serialize(bs) == knowhere::Status::success);
        check("flat_serialized_nonempty", bs.GetByName("FLAT") != nullptr && bs.GetByName("FLAT")->size > 0);
        // bitset filter: mask out id 5 -> nearest becomes 6
        uint8_t bits[2] = {0x20, 0x00};
        auto res3 = idx.Search(knowhere::GenDataSet(1, d, qv), cfg, knowhere::BitsetView(bits, n));
        check("flat_bitset_filter", res3.has_value() && res3.value()->GetIds()[0] == 6 && res3.value()->GetIds()[1] == 4);
    }
    // BIN_FLAT / HAMMING: 8 rows of 16 bits, row i = i repeated in low byte, query = row 3.
    {
        const int n = 8, bits_dim = 16;
        std::vector<uint8_t> base(n * 2, 0);
        for (int i = 0; i < n; i++) base[i * 2] = static_cast<uint8_t>(i);
        auto idx = knowhere::IndexFactory::Instance().Create<knowhere::bin1>("BIN_FLAT", mh::Version()).value();
        knowhere::Json cfg;
        cfg["dim"] = bits_dim;
        cfg["metric_type"] = "HAMMING";
        cfg["k"] = 2;
        check("binflat_build", idx.Build(knowhere::GenDataSet(n, bits_dim, base.data()), cfg) == knowhere::Status::success);
        uint8_t q[2] = {3, 0};
        auto res = idx.Search(knowhere::GenDataSet(1, bits_dim, q), cfg, nullptr);
        check("binflat_search_ok", res.has_value());
        if (res.has_value()) {
            check("binflat_hamming_top1", res.value()->GetIds()[0] == 3 && res.value()->GetDistance()[0] == 0.0f);
            // row 2 (0b010) and row 1 (0b001) differ from 0b011 by 1 bit.
            check("binflat_hamming_top2_dist", res.value()->GetDistance()[1] == 1.0f);
        }
    }
    std::printf("SUMMARY pass=%d fail=%d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
