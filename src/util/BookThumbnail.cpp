#include "BookThumbnail.h"

#include <CoverToBmpConverter.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <LibraryFormat.h>
#include <Logging.h>
#include <Memory.h>
#include <Txt.h>
#include <Xtc.h>

#include <algorithm>
#include <array>

#include "components/UITheme.h"

namespace book_thumbnail {
namespace {
constexpr char CACHE_DIR[] = "/.crosspoint";

// Path and size of the last failures. Past the limit the oldest is tried again.
std::array<uint64_t, 64> failures{};
size_t nextFailure = 0;

uint64_t failureKey(const std::string& bookPath, const int height) {
  return library::clixPathHash(bookPath.data(), bookPath.size()) + static_cast<uint64_t>(height);
}

void markFailed(const std::string& bookPath, const int height, std::string& coverPath) {
  failures[nextFailure] = failureKey(bookPath, height);
  nextFailure = (nextFailure + 1) % failures.size();
  coverPath.clear();
}

bool failed(const std::string& bookPath, const int height) {
  return std::find(failures.begin(), failures.end(), failureKey(bookPath, height)) != failures.end();
}
}  // namespace

std::string pathTemplate(const std::string& bookPath) {
  // Constructors only derive cache paths. The objects are too large for a task stack.
  if (FsHelpers::hasReflowableBookExtension(bookPath)) {
    const auto epub = makeUniqueNoThrow<Epub>(bookPath, CACHE_DIR);
    if (epub) return epub->getThumbBmpPath();
    LOG_ERR("THUMB", "OOM: EPUB thumbnail path");
  } else if (FsHelpers::hasXtcExtension(bookPath)) {
    const auto xtc = makeUniqueNoThrow<Xtc>(bookPath, CACHE_DIR);
    if (xtc) return xtc->getThumbBmpPath();
    LOG_ERR("THUMB", "OOM: XTC thumbnail path");
  }
  return {};
}

bool missing(const std::string& bookPath, const std::string& coverPath, const int height) {
  if (failed(bookPath, height)) return false;
  return coverPath.empty() || !Storage.exists(UITheme::getCoverThumbPath(coverPath, height).c_str());
}

void make(const std::string& bookPath, std::string& coverPath, const int height,
          const std::function<void()>& beforeWork) {
  if (failed(bookPath, height)) {
    coverPath.clear();
    return;
  }
  if (!missing(bookPath, coverPath, height)) return;

  const int pixels = UITheme::coverThumbPixels(height);
  const auto startWork = [&beforeWork] {
    if (beforeWork) beforeWork();
  };
  if (FsHelpers::hasReflowableBookExtension(bookPath)) {
    const auto epub = makeUniqueNoThrow<Epub>(bookPath, CACHE_DIR);
    if (!epub) {
      LOG_ERR("THUMB", "OOM: cover EPUB");
      return;
    }
    coverPath = epub->getThumbBmpPath();
    const auto thumbPath = epub->getThumbBmpPath(pixels);
    if (Storage.exists(thumbPath.c_str())) return;

    if (Txt::isTxtOrMd(bookPath)) {
      const auto companionCover = Txt::findCompanionCoverImage(bookPath);
      if (companionCover.empty()) {
        markFailed(bookPath, height, coverPath);
        return;
      }
      startWork();
      epub->setupCacheDir();
      if (CoverToBmpConverter::coverFileToBmpFile(companionCover, thumbPath, pixels)) return;
    } else {
      startWork();
      if (epub->generateThumbBmpFromSource(pixels)) return;
    }
  } else if (FsHelpers::hasXtcExtension(bookPath)) {
    const auto xtc = makeUniqueNoThrow<Xtc>(bookPath, CACHE_DIR);
    if (!xtc) {
      LOG_ERR("THUMB", "OOM: cover XTC");
      return;
    }
    coverPath = xtc->getThumbBmpPath();
    if (Storage.exists(xtc->getThumbBmpPath(pixels).c_str())) return;
    if (xtc->load()) {
      startWork();
      if (xtc->generateThumbBmp(pixels)) return;
    }
  }
  markFailed(bookPath, height, coverPath);
}

}  // namespace book_thumbnail
