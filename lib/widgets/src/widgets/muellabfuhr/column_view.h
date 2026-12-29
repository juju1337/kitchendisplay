#pragma once

// The column of the garbage collection widget: one row per bin, the bin that
// is emptied next first.

#include <string>
#include <vector>

#include "ui/icons.h"
#include "widgets/muellabfuhr/widget.h"

namespace widgets::muellabfuhr {

// The next date of every bin that has one (not before today), soonest first,
// the same day in the order of the names.
struct Row {
  std::string name;
  int64_t day = 0;  // local days since 1970
};
std::vector<Row> rowsFor(const Bins& bins, int64_t today);

// The symbol of a bin by its name: a banana for the organic waste bin, a
// newspaper for the paper bin, the recycling symbol for the yellow bin (or
// "Wertstoff", "Verpackung"), the plain bin for the rest and for every name
// that is not known.
const ui::Icon& iconFor(const std::string& name);

class WasteColumnView : public View {
 public:
  explicit WasteColumnView(const WasteSource& source) : source_(source) {}

  std::vector<const DataSource*> sources() const override { return {&source_}; }
  std::string title(ui::Language language) const override;
  void draw(ui::Canvas& canvas, const DrawContext& context) override;

 private:
  const WasteSource& source_;
};

}  // namespace widgets::muellabfuhr
