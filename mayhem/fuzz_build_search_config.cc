// Build a tiny index from fixed vectors with an attacker-controlled JSON config, then search it with an
// attacker-controlled bitset filter (including all-ones). First byte: index type. Next 8 bytes: bitset
// over the 64 rows. The rest: the JSON config text.
#include <cstring>
#include <vector>

#include "harness_common.h"

namespace {
const char* const kTypes[] = {knowhere::IndexEnum::INDEX_FAISS_IDMAP, knowhere::IndexEnum::INDEX_FAISS_IVFFLAT,
                              knowhere::IndexEnum::INDEX_FAISS_IVFSQ8, knowhere::IndexEnum::INDEX_HNSW};
constexpr int kRows = 64;
constexpr int kDim = 8;
}  // namespace

extern "C" int LLVMFuzzerInitialize(int*, char***) {
    mh::InitKnowhere();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size < 10) {
        return -1;
    }
    const char* type = kTypes[data[0] % 4];
    uint8_t bits[kRows / 8];
    memcpy(bits, data + 1, sizeof(bits));
    auto cfg = knowhere::Json::parse(std::string(reinterpret_cast<const char*>(data + 9), size - 9), nullptr, false);
    if (cfg.is_discarded() || !cfg.is_object()) {
        return -1;
    }
    auto created = knowhere::IndexFactory::Instance().Create<knowhere::fp32>(type, mh::Version());
    if (!created.has_value()) {
        return -1;
    }
    auto index = created.value();
    std::vector<float> base(kRows * kDim);
    for (int i = 0; i < kRows * kDim; i++) {
        base[i] = static_cast<float>((i * 37) % 101) / 10.0f;
    }
    auto train = knowhere::GenDataSet(kRows, kDim, base.data());
    if (index.Build(train, cfg) != knowhere::Status::success) {
        return 0;
    }
    std::vector<float> q(base.begin(), base.begin() + kDim);
    auto query = knowhere::GenDataSet(1, kDim, q.data());
    knowhere::BitsetView bitset(bits, kRows);
    (void)index.Search(query, cfg, bitset);
    return 0;
}
