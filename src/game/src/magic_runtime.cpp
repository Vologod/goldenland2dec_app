#include "gl/game/magic_runtime.hpp"

#include "gl/assets/cp1251.hpp"

#include <utility>

namespace gl::game {
MagicCatalog::MagicCatalog(Loader loader) : loader_(std::move(loader)) {}

MagicCatalog MagicCatalog::from_vfs(const gl::assets::GameVfs& vfs) {
    return MagicCatalog([&vfs](std::string_view name) {
        std::string path = "magic/";
        path += name;
        path += ".mdf";
        return vfs.read(gl::assets::normalize_virtual_path(path));
    });
}

gl::Result<const gl::assets::MdfFile*> MagicCatalog::load(std::string_view name) {
    const std::string key(name);
    const auto found = cache_.find(key);
    if (found != cache_.end()) return &found->second;
    if (!loader_) return gl::Error{gl::ErrorCode::unsupported, "magic catalog has no loader"};
    auto data = loader_(name);
    if (!data) return data.error();
    auto parsed = gl::assets::parse_mdf(data.value());
    if (!parsed) return parsed.error();
    const auto inserted = cache_.emplace(key, std::move(parsed.value()));
    return &inserted.first->second;
}

void MagicCatalog::clear() { cache_.clear(); }

void MagicRuntime::set_catalog(MagicCatalog* catalog) { catalog_ = catalog; }

gl::Result<void> MagicRuntime::spawn(std::string_view name, std::int32_t x, std::int32_t y,
                                     std::uint64_t now_ms) {
    if (catalog_ == nullptr)
        return gl::Error{gl::ErrorCode::unsupported, "magic runtime has no catalog"};
    auto def = catalog_->load(name);
    if (!def) return def.error();
    active_.push_back(ActiveMagic{std::string(name), x, y, now_ms, def.value()});
    return {};
}

void MagicRuntime::update(std::uint64_t now_ms) {
    for (auto it = active_.begin(); it != active_.end();) {
        const std::uint64_t life =
            static_cast<std::uint64_t>(it->def ? it->def->timeline_ms : 0) +
            kMagicPostTimelineMs;
        if (now_ms >= it->start_ms && now_ms - it->start_ms > life)
            it = active_.erase(it);
        else
            ++it;
    }
}

void MagicRuntime::clear() { active_.clear(); }
} // namespace gl::game
