#include <atomic>
#include <print>
#include <random>
#include <thread>
#include <vector>

namespace {
int *allocate_and_get(std::vector<std::atomic<int *>> &vec, int idx) {
  int *ptr = vec[idx].load(std::memory_order_acquire);

  if (ptr == nullptr) {
    int *new_ptr = new int(1);
    if (!vec[idx].compare_exchange_strong(
            ptr,
            new_ptr,
            std::memory_order_release)) {
      delete new_ptr; // Lost the race, ptr now contains the winner's pointer
    }
  }
  return ptr;
}

int *get(std::vector<std::atomic<int *>> &vec, int idx) {
  return vec[idx].load(std::memory_order_acquire);
}
} // namespace

void loop(std::vector<std::atomic<int *>> &vec, std::atomic<bool> &done) {
  std::random_device rd; // a seed source for the random number engine
  std::mt19937 gen(rd()); // mersenne_twister_engine seeded with rd()
  std::uniform_int_distribution<> idx_dist(0, vec.size() - 1);
  std::bernoulli_distribution get_alloc_dist(0.9);

  std::uint64_t found_nullptr = 0;

  while (!done.load(std::memory_order_acquire)) {
    std::size_t idx = idx_dist(gen);
    if (get_alloc_dist(gen)) {
      if (get(vec, idx) != nullptr) {
        ++found_nullptr;
      }
    } else {
      allocate_and_get(vec, idx);
    }
  }
  std::println("found {} nullptrs", found_nullptr);
}

void check_if_done(
    std::vector<std::atomic<int *>> &vec,
    std::atomic<bool> &done) {
  while (true) {
    bool found_null = false;
    for (std::atomic<int *> &ptr : vec) {
      if (ptr.load(std::memory_order_relaxed) == nullptr) {
        found_null = true;
        break;
      }
    }
    if (!found_null) {
      done.store(true, std::memory_order_release);
      return;
    }
  }
}

int main() {
  std::vector<std::atomic<int *>> vec(1'000'000);
  std::atomic<bool> done{false};
  std::vector<std::thread> threads;
  threads.reserve(8);
  for (int i = 0; i < 7; ++i) {
    threads.emplace_back(loop, std::ref(vec), std::ref(done));
  }
  threads.emplace_back(check_if_done, std::ref(vec), std::ref(done));

  for (auto &t : threads) {
    t.join();
  }

  return 0;
}

//int *allocate_and_get(std::vector<std::atomic<int *>> &vec, int idx) {
//  int *ptr = vec[idx].load(std::memory_order_acquire);
//
//  if (ptr == nullptr) {
//    int *new_ptr = new int();
//    if (!vec[idx].compare_exchange_strong(
//            ptr,
//            new_ptr,
//            std::memory_order_release)) {
//      delete new_ptr; // Lost the race, ptr now contains the winner's pointer
//    }
//  }
//  return ptr;
//}
//int *get(std::vector<std::atomic<int *>> &vec, int idx) {
//  return vec[idx].load(std::memory_order_acquire);
//}
