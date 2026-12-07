// Frozen before fresh validation against seven rivals.
window.pocketRule = {
  takeVisible(rank, high) {
    return rank <= 1 || (rank === 2 && high >= 9);
  },
  keepStock(rank) {
    return rank <= 2;
  },
  target(high) {
    return high >= 7 ? "high" : "hidden";
  },
};
