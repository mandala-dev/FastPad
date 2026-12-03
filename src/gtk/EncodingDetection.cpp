#include "EncodingDetection.h"
#include "compact_enc_det/compact_enc_det.h"
#include <algorithm>

const char* detectCharset(std::string_view bytes)
{
    // Match the sample size and detector options used in the Windows document loader.
    auto sample = static_cast<int>(std::min<size_t>(bytes.size(), 128 * 1024));
    int consumed = 0;
    bool reliable = false;
    auto encoding = CompactEncDet::DetectEncoding(bytes.data(), sample, nullptr, nullptr, nullptr,
        UNKNOWN_ENCODING, UNKNOWN_LANGUAGE, CompactEncDet::WEB_CORPUS, true, &consumed, &reliable);
    return MimeEncodingName(encoding);
}
