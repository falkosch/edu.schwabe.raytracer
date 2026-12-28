#include "vectorization_tests.h"

#include <cstring>
#include <utility>

// MSVC 19.52 can take a 256-bit vector whose lower half is literally zero for the zero vector that the same function
// needs (joinHalves keeps the library's vectors from that). Whether it does depends on the whole function, so the
// functions here are generated from seeds, and the tests take the seeds that went wrong without joinHalves.
namespace vectorization::test {
  namespace {
#ifdef _MSC_VER
#define JOIN_HALVES_TEST_NOINLINE __declspec(noinline)
#else
#define JOIN_HALVES_TEST_NOINLINE __attribute__((noinline))
#endif

    // Where a lane's value comes from: a literal, a volatile variable or an argument
    enum class Source : UInt_8 { ZERO, ONE, VARIABLE, ARGUMENT };

    constexpr int VARIABLE_VALUE = 5;
    constexpr int ARGUMENT_VALUE = 7;
    constexpr ASizeT VECTOR_COUNT = 5;

    using Sources = std::array<std::array<Source, VectorSizes::X8>, VECTOR_COUNT>;

    // The lanes of a function's vectors: a third each of zero vectors, of zero lower halves and of any lanes
    [[nodiscard]] consteval Sources sourcesOf(const UInt_32 seed, const ASizeT laneCount) {
      UInt_32 state = seed * 2654435769u + 1u;
      const auto random = [&state](const UInt_32 count) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (state >> 8) % count;
      };
      Sources sources{};
      for (auto &vector : sources) {
        const auto kind = random(3);
        const auto unknown = random(2) == 0 ? Source::VARIABLE : Source::ARGUMENT;
        for (ASizeT lane = 0; lane < laneCount; ++lane) {
          const std::array choices{Source::ZERO, unknown, Source::ONE, kind == 1 ? unknown : Source::ZERO};
          const auto choice = choices[random(4)];
          vector[lane] = kind == 0 || (kind == 1 && lane < laneCount / 2) ? Source::ZERO : choice;
        }
      }
      return sources;
    }

    template <typename VectorType, UInt_32 Seed>
    constexpr Sources SOURCES = sourcesOf(Seed, VectorType::SIZE);

    template <typename VectorType>
    using Components = std::array<typename VectorType::ValueType, VectorType::SIZE>;

    template <typename Value>
    volatile Value variable = VARIABLE_VALUE;

    template <Source From, typename Value>
    [[nodiscard]] Value laneFrom(const Value argument) noexcept {
      if constexpr (From == Source::ZERO) {
        return Value{0};
      } else if constexpr (From == Source::ONE) {
        return Value{1};
      } else if constexpr (From == Source::VARIABLE) {
        return variable<Value>;
      } else {
        return argument;
      }
    }

    template <typename VectorType, UInt_32 Seed, ASizeT Vector, ASizeT... Lanes>
    [[nodiscard]] VectorType
    make(const typename VectorType::ValueType argument, std::index_sequence<Lanes...> /*lanes*/) noexcept {
      return VectorType(laneFrom<SOURCES<VectorType, Seed>[Vector][Lanes]>(argument)...);
    }

    template <typename VectorType>
    JOIN_HALVES_TEST_NOINLINE void write(Components<VectorType> &target, const VectorType &vector) noexcept {
      std::memcpy(target.data(), &vector, sizeof target);
    }

    template <typename VectorType, UInt_32 Seed>
    JOIN_HALVES_TEST_NOINLINE void makeVectors(
        std::array<Components<VectorType>, VECTOR_COUNT> &target, const typename VectorType::ValueType argument
    ) noexcept {
      constexpr std::make_index_sequence<VectorType::SIZE> LANES;
      const auto a = make<VectorType, Seed, 0>(argument, LANES);
      const auto b = make<VectorType, Seed, 1>(argument, LANES);
      const auto c = make<VectorType, Seed, 2>(argument, LANES);
      const auto d = make<VectorType, Seed, 3>(argument, LANES);
      const auto e = make<VectorType, Seed, 4>(argument, LANES);
      write(target[0], a);
      write(target[1], b);
      write(target[2], c);
      write(target[3], d);
      write(target[4], e);
    }

    template <typename VectorType, UInt_32 Seed>
    [[nodiscard]] bool isMadeRight() noexcept {
      constexpr std::array VALUES{0, 1, VARIABLE_VALUE, ARGUMENT_VALUE};
      std::array<Components<VectorType>, VECTOR_COUNT> vectors{};
      makeVectors<VectorType, Seed>(vectors, static_cast<typename VectorType::ValueType>(ARGUMENT_VALUE));
      for (ASizeT vector = 0; vector < VECTOR_COUNT; ++vector) {
        for (ASizeT lane = 0; lane < VectorType::SIZE; ++lane) {
          const auto expected = VALUES[static_cast<ASizeT>(SOURCES<VectorType, Seed>[vector][lane])];
          if (vectors[vector][lane] != static_cast<typename VectorType::ValueType>(expected)) {
            return false;
          }
        }
      }
      return true;
    }

    template <typename VectorType, UInt_32... Seeds>
    void assertVectorsAreMadeRight() {
      const auto assertSeed = [](const bool isRight, const UInt_32 seed) {
        Assert::IsTrue(isRight, (L"a vector is wrong in the function of seed " + std::to_wstring(seed)).c_str());
      };
      (assertSeed(isMadeRight<VectorType, Seeds>(), Seeds), ...);
    }
  }

  TEST_CLASS(JoinHalvesTest) {
  public:
    // Each of these seeds went wrong with _mm256_set_pd in v_f64_4's constructor (release, MSVC 19.52.37032)
    TEST_METHOD(keepsZeroVectorsOfDoublesZero) {
      assertVectorsAreMadeRight<v_f64_4, 554, 2452, 4151, 4253, 4264, 4362, 4739, 4952>();
    }

    // This one with _mm256_set_epi64x
    TEST_METHOD(keepsZeroVectorsOf64BitIntegersZero) {
      assertVectorsAreMadeRight<v_i64_4, 393>();
      assertVectorsAreMadeRight<v_ui64_4, 393>();
    }
  };
}
