#pragma once

namespace archforge
{

/// Name of the engine. Placeholder API: gives the engine library a symbol to link
/// against and the tests something to check; replace it with real modules.
[[nodiscard]] const char* engine_name() noexcept;

} // namespace archforge