#pragma once

#include <Bitmap.h>
#include <FreeInkUICore.h>
#include <HalMemory.h>
#include <HalStorage.h>

#include <array>
#include <string>

class GfxRenderer;

// Screen-lifetime thumbnail decoding and PSRAM region snapshots.
class HomeCoverCache {
 public:
  static constexpr size_t MAX_COVERS = 7;
  // Bound draws a false spine along the art; Plain rounds the corners. Small is
  // Plain for list rows: cheap enough to read from the card on every repaint.
  enum class Style : uint8_t { Bound, Plain, Small };
  explicit HomeCoverCache(GfxRenderer& renderer, Style style = Style::Bound) : renderer(renderer), style(style) {}
  void begin();
  void prepare();
  void invalidate();
  void invalidate(size_t index);
  void setStyle(Style value);
  // surround is the color around the cover, visible at its rounded corners.
  bool paint(freeink::ui::Rect rect, size_t index, const std::string& path,
             freeink::ui::Color surround = freeink::ui::Color::White);
  // Exact height to generate a thumbnail at: rescaling a dithered 1-bit image
  // aliases badly. Seven percent over the slot, so the usual 5:8 cover still
  // fills its 2:3 width; the rest is cropped at the top and bottom.
  static int thumbHeight(int slotHeight) { return slotHeight * 107 / 100; }

 private:
  struct CachedCover {
    freeink::ui::Rect rect{};
    size_t offset = 0;
    size_t bytes = 0;
    bool valid = false;
  };
  HalMemory::PsramBuffer coverCache;
  std::array<CachedCover, MAX_COVERS> cachedCovers{};
  size_t coverCacheCapacity = 0;
  size_t coverCacheUsed = 0;
  int coverCacheOrientation = -1;
  bool coverCacheInverted = false;

  HalFile coverFile;
  Bitmap coverBitmap{coverFile};
  GfxRenderer& renderer;
  Style style;

  bool paintArt(freeink::ui::Rect rect, const std::string& path);
  void paintBound(freeink::ui::Rect rect, bool hasArt);
  void paintPlain(freeink::ui::Rect rect, bool hasArt, freeink::ui::Color surround);
};

// "42%", the NEW mark of a book never opened, or null. progress is -1 when unknown.
const char* coverProgressLabel(int progress, bool opened, char (&buffer)[8]);

// The label in the top right corner of a Plain cover.
void drawCoverBadge(freeink::ui::DrawTarget& target, freeink::ui::Rect cover, const char* label);
