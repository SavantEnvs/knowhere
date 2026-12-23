// Shared setup for the knowhere harnesses.
#pragma once
#include <glog/logging.h>

#include <cstdint>
#include <string>

#include "knowhere/binaryset.h"
#include "knowhere/comp/index_param.h"
#include "knowhere/comp/knowhere_config.h"
#include "knowhere/config.h"
#include "knowhere/dataset.h"
#include "knowhere/index/index_factory.h"
#include "knowhere/version.h"

namespace mh {

inline void InitKnowhere() {
    FLAGS_minloglevel = 3;  // keep stderr quiet; ASan/UBSan reports are unaffected
    knowhere::KnowhereConfig::SetBuildThreadPoolSize(2);
    knowhere::KnowhereConfig::SetSearchThreadPoolSize(2);
}

inline int32_t Version() {
    return knowhere::Version::GetCurrentVersion().VersionNumber();
}

// The serialized-index bytes go under the name the index looks for (its Type()).
inline knowhere::BinarySet OneBinary(const std::string& name, const uint8_t* data, size_t size) {
    knowhere::BinarySet bs;
    std::shared_ptr<uint8_t[]> buf(new uint8_t[size ? size : 1]);
    if (size) {
        memcpy(buf.get(), data, size);
    }
    bs.Append(name, buf, static_cast<int64_t>(size));
    return bs;
}

}  // namespace mh
