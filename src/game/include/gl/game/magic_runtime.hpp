#pragma once
#include "gl/assets/mdf.hpp"
#include "gl/assets/result.hpp"
#include "gl/assets/vfs.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace gl::game {
constexpr std::uint64_t kMagicPostTimelineMs = 3000;

struct ActiveMagic {
    std::string name;
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::uint64_t start_ms = 0;
    const gl::assets::MdfFile* def = nullptr;
};

class MagicCatalog {
  public:
    using Loader = std::function<gl::Result<gl::assets::Bytes>(std::string_view name)>;

    explicit MagicCatalog(Loader loader = {});
    static MagicCatalog from_vfs(const gl::assets::GameVfs& vfs);
    gl::Result<const gl::assets::MdfFile*> load(std::string_view name);
    void clear();

  private:
    Loader loader_;
    std::map<std::string, gl::assets::MdfFile, std::less<>> cache_;
};

class MagicRuntime {
  public:
    void set_catalog(MagicCatalog* catalog);
    gl::Result<void> spawn(std::string_view name, std::int32_t x, std::int32_t y,
                           std::uint64_t now_ms);
    void update(std::uint64_t now_ms);
    std::span<const ActiveMagic> active() const { return active_; }
    void clear();

  private:
    MagicCatalog* catalog_ = nullptr;
    std::vector<ActiveMagic> active_;
};
} // namespace gl::game
