#include <rex/logging/log_category.h>
#include <cstddef>
namespace rex::memory { size_t GetPageSize(){return 16384;} }
namespace rex::log::detail { void WriteArgs(const LogCategory&, Level, std::string_view, std::format_args) noexcept {} }
