#pragma once

namespace Layout {
// Calendar days, not elapsed 24-hour periods. Only today can be undone.
struct Habit {
  int last=0, series=0, best=0, previousBest=0;
  int streak(int today) const {
    return last==today || last==today-1 ? series : 0;
  }
  void toggle(int today) {
    if (last==today) {
      --series;
      last=series ? today-1 : 0;
      best=previousBest;
    } else {
      series=streak(today)+1;
      previousBest=best;
      if (series>best) best=series;
      last=today;
    }
  }
};
}
