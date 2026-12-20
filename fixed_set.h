#pragma once

#include <algorithm>
#include <cstdint>
#include <random>
#include <vector>

class FixedSet {
public:
    void Initialize(const std::vector<int>& numbers);
    bool Contains(int number) const;

private:
    static constexpr int64_t kPrime = 2147483647LL;
    static constexpr int64_t kShift = 1000000000LL;
    static constexpr int64_t kSpaceFactor = 4;

    class Hash {
    public:
        Hash(int64_t multiplier, int64_t increment)
            : multiplier_(multiplier), increment_(increment) {}

        int operator()(int key) const {
            int64_t shifted_key = static_cast<int64_t>(key) + kShift;
            int64_t mixed = ((multiplier_ * shifted_key) + increment_) % kPrime;
            return static_cast<int>(mixed);
        }

    private:
        int64_t multiplier_;
        int64_t increment_;
    };

    struct Slot {
        int value = 0;
        bool used = false;
    };

    static Hash NewHash(std::mt19937* rnd,
                        std::uniform_int_distribution<int64_t>* distribution) {
        int64_t multiplier = 0;
        while (multiplier == 0) {
            multiplier = (*distribution)(*rnd);
        }

        int64_t increment = (*distribution)(*rnd);
        return {multiplier, increment};
    }

    template <class Predicate>
    static Hash ChooseHash(
        const Predicate& predicate, std::mt19937* rnd,
        std::uniform_int_distribution<int64_t>* distribution) {
        while (true) {
            Hash hash = NewHash(rnd, distribution);
            if (predicate(hash)) {
                return hash;
            }
        }
    }

    template <class PutNumber>
    static bool DistributeNumbers(std::vector<int>::const_iterator begin,
                                  std::vector<int>::const_iterator end,
                                  const Hash& hash, int length,
                                  const PutNumber& put_number) {
        for (auto pos = begin; pos != end; ++pos) {
            int value = *pos;
            int group = hash(value) % length;
            if (!put_number(group, value)) {
                return false;
            }
        }
        return true;
    }

    static int64_t CalculateSumOfSquares(const std::vector<int>& numbers,
                                         const Hash& hash,
                                         std::vector<int>* counts) {
        const int kCount = static_cast<int>(numbers.size());
        std::fill(counts->begin(), counts->end(), 0);
        int64_t space = 0;
        DistributeNumbers(numbers.begin(), numbers.end(), hash, kCount,
                          [&](int group, int) {
                              int& bucket_size = (*counts)[group];
                              space += (2LL * bucket_size) + 1;
                              ++bucket_size;
                              return space <= kSpaceFactor * kCount;
                          });
        return space;
    }

    class Bucket {
    public:
        void Initialize(const std::vector<int>& numbers, int begin, int end,
                        std::mt19937* rnd,
                        std::uniform_int_distribution<int64_t>* distribution);
        bool Contains(int number) const;

    private:
        Hash hash_{1, 0};
        std::vector<Slot> slots_;
    };

    void ChooseOuterHash(const std::vector<int>& numbers,
                         std::vector<int>* counts);

    Hash outer_hash_{1, 0};
    std::vector<Bucket> buckets_;
    std::mt19937 rnd_{std::random_device{}()};
    std::uniform_int_distribution<int64_t> distribution_{0, kPrime - 1};
};

inline void FixedSet::Bucket::Initialize(
    const std::vector<int>& numbers, int begin, int end, std::mt19937* rnd,
    std::uniform_int_distribution<int64_t>* distribution) {
    std::vector<Slot>().swap(slots_);
    const int kCount = end - begin;
    if (kCount == 0) {
        return;
    }
    // The accepted outer hash guarantees that this size is at most 4n.
    const int kLength = static_cast<int>(1LL * kCount * kCount);
    slots_.resize(kLength);
    if (kCount == 1) {
        slots_[0] = {numbers[begin], true};
        return;
    }
    hash_ = ChooseHash(
        [&](const Hash& hash) {
            std::fill(slots_.begin(), slots_.end(), Slot{});
            return DistributeNumbers(numbers.begin() + begin,
                                     numbers.begin() + end, hash, kLength,
                                     [&](int group, int value) {
                                         Slot& slot = slots_[group];
                                         if (slot.used) {
                                             return false;
                                         }
                                         slot = {value, true};
                                         return true;
                                     });
        },
        rnd, distribution);
}

inline bool FixedSet::Bucket::Contains(int number) const {
    if (slots_.empty()) {
        return false;
    }
    const Slot& slot = slots_[hash_(number) % static_cast<int>(slots_.size())];
    return slot.used && slot.value == number;
}

inline void FixedSet::ChooseOuterHash(const std::vector<int>& numbers,
                                      std::vector<int>* counts) {
    const int kCount = static_cast<int>(numbers.size());
    outer_hash_ = ChooseHash(
        [&](const Hash& hash) {
            return CalculateSumOfSquares(numbers, hash, counts) <=
                   kSpaceFactor * kCount;
        },
        &rnd_, &distribution_);
}

inline void FixedSet::Initialize(const std::vector<int>& numbers) {
    std::vector<Bucket>().swap(buckets_);
    const int kCount = static_cast<int>(numbers.size());
    if (kCount == 0) {
        return;
    }
    std::vector<int> counts(kCount);
    ChooseOuterHash(numbers, &counts);
    std::vector<int> begin(kCount + 1, 0);
    for (int i = 0; i < kCount; ++i) {
        begin[i + 1] = begin[i] + counts[i];
    }
    std::vector<int> next = begin;
    std::vector<int> grouped(kCount);
    DistributeNumbers(numbers.begin(), numbers.end(), outer_hash_, kCount,
                      [&](int group, int value) {
                          grouped[next[group]++] = value;
                          return true;
                      });

    buckets_.resize(kCount);
    for (int i = 0; i < kCount; ++i) {
        buckets_[i].Initialize(grouped, begin[i], begin[i + 1], &rnd_,
                               &distribution_);
    }
}

inline bool FixedSet::Contains(int number) const {
    if (buckets_.empty()) {
        return false;
    }
    const Bucket& bucket =
        buckets_[outer_hash_(number) % static_cast<int>(buckets_.size())];
    return bucket.Contains(number);
}
