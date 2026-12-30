#pragma once

// The column of the garbage collection widget: "Heute", "Morgen" and
// "Demnächst" with the bins emptied then, the soonest first.

#include <string>
#include <vector>

#include "widgets/garbage/widget.h"

namespace widgets::garbage {

// One bin on one day.
struct Collection {
  std::string name;
  Kind kind = Kind::kOther;
  Date date;
};

// The next collection of every bin and, after them, the later ones; each
// part with the soonest first.
struct Upcoming {
  std::vector<Collection> next;
  std::vector<Collection> later;
};
Upcoming upcomingOf(const Bins& bins, int64_t today);

class GarbageColumnView : public View {
 public:
  GarbageColumnView(const GarbageSource& source, ui::SizeStep step)
      : source_(source), step_(step) {}

  std::vector<const DataSource*> sources() const override { return {&source_}; }
  // Bins entered by hand are shown while no calendar could be read.
  bool handlesStates() const override { return true; }
  std::string title(ui::Language language) const override;
  void drawTitle(ui::Canvas& canvas, ui::Language language) override;
  void draw(ui::Canvas& canvas, const DrawContext& context) override;

 private:
  const GarbageSource& source_;
  const ui::SizeStep step_;
};

}  // namespace widgets::garbage
