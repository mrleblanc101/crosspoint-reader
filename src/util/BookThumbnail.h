#pragma once

#include <functional>
#include <string>

// Cover thumbnails kept in each book's cache folder, one file per height.
// Render task only.
namespace book_thumbnail {

// Cache path with a [HEIGHT] placeholder for UITheme::getCoverThumbPath(), or
// empty for a file that has no thumbnail. Reads nothing from the card.
std::string pathTemplate(const std::string& bookPath);

// Worth calling make() for this height? No after a failure in this boot.
bool missing(const std::string& bookPath, const std::string& coverPath, int height);

// Makes the thumbnail unless it exists. Sets coverPath to its template, or
// clears it when the book has no usable cover. beforeWork runs once, before a
// slow step. One parser is alive at a time, on the heap.
void make(const std::string& bookPath, std::string& coverPath, int height,
          const std::function<void()>& beforeWork = {});

}  // namespace book_thumbnail
