// Deserialize attacker-controlled bytes as a binary-vector index (BIN_FLAT / BIN_IVF_FLAT), then search
// with Jaccard or Hamming. The first byte picks the index type, the second the metric.
#include <cstring>
#include <vector>

#include "harness_common.h"

namespace {
const char* const kTypes[] = {knowhere::IndexEnum::INDEX_FAISS_BIN_IDMAP, knowhere::IndexEnum::INDEX_FAISS_BIN_IVFFLAT};
const char* const kMetrics[] = {"JACCARD", "HAMMING", "SUPERSTRUCTURE", "SUBSTRUCTURE"};
constexpr int kDimBits = 128;
}  // namespace

extern "C" int LLVMFuzzerInitialize(int*, char***) {
    mh::InitKnowhere();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size < 3) {
        return -1;
    }
    const char* type = kTypes[data[0] % 2];
    const char* metric = kMetrics[data[1] % 4];
    auto created = knowhere::IndexFactory::Instance().Create<knowhere::bin1>(type, mh::Version());
    if (!created.has_value()) {
        return -1;
    }
    auto index = created.value();
    knowhere::Json cfg;
    cfg["dim"] = kDimBits;
    cfg["metric_type"] = metric;
    cfg["k"] = 4;
    cfg["nprobe"] = 4;
    knowhere::BinarySet bs = mh::OneBinary(type, data + 2, size - 2);
    if (index.Deserialize(bs, cfg) != knowhere::Status::success) {
        return 0;
    }
    std::vector<uint8_t> q(kDimBits / 8, 0xA5);
    auto query = knowhere::GenDataSet(1, kDimBits, q.data());
    (void)index.Search(query, cfg, nullptr);
    return 0;
}
