#pragma once
#include <string_view>

namespace gx_paint {
// Lower-case basename, without the exporter path. Valid while this id is live.
std::string_view Name(int id);
void Start(bool headless);
void CancelQueued();
void Forget();
}
