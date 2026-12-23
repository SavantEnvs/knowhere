// Deserialize attacker-controlled bytes as a sparse inverted index (SPARSE_INVERTED_INDEX / SPARSE_WAND),
// then search with a small sparse query. The first byte picks the index type and metric.
#include <cstring>

#include "harness_common.h"
#include "knowhere/sparse_utils.h"

namespace {
const char* const kTypes[] = {knowhere::IndexEnum::INDEX_SPARSE_INVERTED_INDEX, knowhere::IndexEnum::INDEX_SPARSE_WAND};
const char* const kMetrics[] = {"IP", "BM25"};
}  // namespace

extern "C" int LLVMFuzzerInitialize(int*, char***) {
    mh::InitKnowhere();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size < 2) {
        return -1;
    }
    const char* type = kTypes[data[0] & 1];
    const char* metric = kMetrics[(data[0] >> 1) & 1];
    auto created = knowhere::IndexFactory::Instance().Create<knowhere::sparse_u32_f32>(type, mh::Version());
    if (!created.has_value()) {
        return -1;
    }
    auto index = created.value();
    knowhere::Json cfg;
    cfg["metric_type"] = metric;
    cfg["k"] = 4;
    cfg["drop_ratio_search"] = 0.0;
    knowhere::BinarySet bs = mh::OneBinary(type, data + 1, size - 1);
    if (index.Deserialize(bs, cfg) != knowhere::Status::success) {
        return 0;
    }
    auto tensor = std::make_unique<knowhere::sparse::SparseRow<float>[]>(1);
    knowhere::sparse::SparseRow<float> row(3);
    row.set_at(0, 1, 1.0f);
    row.set_at(1, 5, 0.5f);
    row.set_at(2, 9, 2.0f);
    tensor[0] = std::move(row);
    auto query = knowhere::GenDataSet(1, 16, tensor.release());
    query->SetIsOwner(true);
    query->SetIsSparse(true);
    (void)index.Search(query, cfg, nullptr);
    return 0;
}
