// Deserialize attacker-controlled bytes as a float32 vector index (FLAT / IVF / HNSW families), then
// run one search on whatever loaded. The first input byte picks the index type.
#include <cstring>
#include <vector>

#include "harness_common.h"

namespace {
const char* const kTypes[] = {
    knowhere::IndexEnum::INDEX_FAISS_IDMAP,   knowhere::IndexEnum::INDEX_FAISS_IVFFLAT,
    knowhere::IndexEnum::INDEX_FAISS_IVFFLAT_CC, knowhere::IndexEnum::INDEX_FAISS_IVFPQ,
    knowhere::IndexEnum::INDEX_FAISS_IVFSQ8,  knowhere::IndexEnum::INDEX_HNSW,
    "HNSW_SQ",                                "HNSW_PQ",
};
constexpr int kDim = 8;
}  // namespace

extern "C" int LLVMFuzzerInitialize(int*, char***) {
    mh::InitKnowhere();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size < 2) {
        return -1;
    }
    const char* type = kTypes[data[0] % (sizeof(kTypes) / sizeof(kTypes[0]))];
    auto created = knowhere::IndexFactory::Instance().Create<knowhere::fp32>(type, mh::Version());
    if (!created.has_value()) {
        return -1;
    }
    auto index = created.value();
    knowhere::Json cfg;
    cfg["dim"] = kDim;
    cfg["metric_type"] = "L2";
    cfg["k"] = 4;
    cfg["nprobe"] = 4;
    cfg["ef"] = 16;
    knowhere::BinarySet bs = mh::OneBinary(type, data + 1, size - 1);
    if (index.Deserialize(bs, cfg) != knowhere::Status::success) {
        return 0;
    }
    std::vector<float> q(kDim, 0.5f);
    auto query = knowhere::GenDataSet(1, kDim, q.data());
    (void)index.Search(query, cfg, nullptr);
    return 0;
}
