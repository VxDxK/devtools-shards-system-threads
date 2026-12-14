#include <charconv>
#include <chrono>
#include <cstdint>
#include <deque>
#include <exception>
#include <functional>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

struct Estimate {
    double milliseconds;
    double area;
};

static std::uint64_t parseArgument(std::string_view token, std::string_view name, std::uint64_t minimum)
{
    if (token.starts_with('+')) {
        token.remove_prefix(1);
    }

    std::uint64_t value          = 0;
    const auto end               = token.data() + token.size();
    const auto [position, error] = std::from_chars(token.data(), end, value);
    if (error != std::errc{} || position != end || value < minimum) {
        const auto requirement = minimum == 0 ? " must be a nonnegative integer" : " must be a positive integer";
        throw std::invalid_argument(std::string(name) + requirement);
    }
    return value;
}

static void countHits(std::uint64_t trials, std::uint64_t seed, std::uint64_t& hits)
{
    constexpr double unitRadius = 1.0;
    std::mt19937_64 random(seed);
    std::uniform_real_distribution<double> coordinate(-unitRadius, unitRadius);

    std::uint64_t count = 0;
    for (std::uint64_t trial = 0; trial < trials; ++trial) {
        const double x = coordinate(random);
        const double y = coordinate(random);
        count += (x * x + y * y <= unitRadius * unitRadius);
    }
    hits = count;
}

static Estimate estimateArea(std::uint64_t radius, std::uint64_t threadCount, std::uint64_t trials, std::uint64_t seed)
{
    std::deque<std::uint64_t> workerHits;
    std::mt19937_64 workerSeeds(seed);
    const auto start = std::chrono::steady_clock::now();
    {
        std::vector<std::jthread> workers;
        const auto trialsPerWorker = trials / threadCount;
        const auto remainder       = trials % threadCount;
        for (std::uint64_t worker = 0; worker < threadCount; ++worker) {
            auto& hits = workerHits.emplace_back(0);
            workers.emplace_back(countHits, trialsPerWorker + (worker < remainder), workerSeeds(), std::ref(hits));
        }
    }
    const std::chrono::duration<double, std::milli> elapsed = std::chrono::steady_clock::now() - start;

    constexpr double samplingSquareArea = 4.0;
    const auto totalHits                = std::accumulate(workerHits.begin(), workerHits.end(), std::uint64_t{0});
    const double radiusValue            = static_cast<double>(radius);
    const double hitRatio               = static_cast<double>(totalHits) / static_cast<double>(trials);
    return {elapsed.count(), samplingSquareArea * radiusValue * radiusValue * hitRatio};
}

int main(int argc, char** argv)
{
    try {
        constexpr int requiredArgumentCount = 2;
        constexpr int argumentCountWithSeed = 3;
        if (argc != requiredArgumentCount && argc != argumentCountWithSeed) {
            throw std::invalid_argument("Usage: system-threads tries [seed]");
        }
        const auto trials = parseArgument(argv[1], "tries", 1);
        const auto seed   = argc == argumentCountWithSeed ? parseArgument(argv[2], "seed", 0) : 0;

        constexpr int decimalPlaces = 3;
        std::cout << std::fixed << std::setprecision(decimalPlaces);
        std::int64_t radius{};
        std::int64_t threadCount{};
        while (std::cin >> radius >> threadCount) {
            if (radius <= 0) {
                throw std::invalid_argument("radius must be a positive integer");
            }
            if (threadCount <= 0) {
                throw std::invalid_argument("thread count must be a positive integer");
            }
            const auto result = estimateArea(radius, threadCount, trials, seed);
            std::cout << result.milliseconds << ' ' << result.area << std::endl;
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
