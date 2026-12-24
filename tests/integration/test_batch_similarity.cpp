#include <bsim/similarity/batch_similarity.hpp>
#include <bsim/similarity/similarity_engine.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

void test_batch_similarity() {
    bsim::BinaryImage first{};
    bsim::BinaryImage second{};
    bsim::BinaryImage third{};

    first.features.byte_histogram[0] = 1.0;
    first.features.ngrams = {1, 2, 3};

    second.features.byte_histogram[0] = 1.0;
    second.features.ngrams = {1, 2, 3};

    third.features.byte_histogram[1] = 1.0;
    third.features.ngrams = {4, 5, 6};

    const std::vector<bsim::BinaryImage> images{
        first,
        second,
        third
    };

    const auto results = bsim::compare_batch(images, 2);

    assert(results.size() == 3);

    assert(results[0].lhs_index == 0);
    assert(results[0].rhs_index == 1);
    assert(std::abs(results[0].similarity.combined_score - 1.0) < 0.001);

    assert(results[1].lhs_index == 0);
    assert(results[1].rhs_index == 2);
    assert(results[1].similarity.combined_score == 0.0);

    assert(results[2].lhs_index == 1);
    assert(results[2].rhs_index == 2);
    assert(results[2].similarity.combined_score == 0.0);
}

void test_single_image() {
    const std::vector<bsim::BinaryImage> images(1);

    const auto results = bsim::compare_batch(images, 2);

    assert(results.empty());
}

void test_empty_corpus() {
    const std::vector<bsim::BinaryImage> images;

    const auto results = bsim::compare_batch(images, 4);

    assert(results.empty());
}

void test_zero_workers_rejected() {
    const std::vector<bsim::BinaryImage> images(2);

    bool threw{false};

    try {
        static_cast<void>(bsim::compare_batch(images, 0));
    } catch (const std::invalid_argument&) {
        threw = true;
    }

    assert(threw);
}

void test_more_workers_than_comparisons() {
    std::vector<bsim::BinaryImage> images(2);

    images[0].features.byte_histogram[0] = 1.0;
    images[0].features.ngrams = {1, 2, 3};

    images[1].features.byte_histogram[0] = 1.0;
    images[1].features.ngrams = {1, 2, 3};

    const auto results = bsim::compare_batch(images, 16);

    assert(results.size() == 1);
    assert(results[0].lhs_index == 0);
    assert(results[0].rhs_index == 1);
    assert(std::abs(results[0].similarity.combined_score - 1.0) < 0.001);
}

std::vector<bsim::BinaryImage> create_test_corpus(std::size_t image_count) {
    std::vector<bsim::BinaryImage> images(image_count);

    for (std::size_t i = 0; i < image_count; ++i) {
        images[i].features.byte_histogram[i % 16] = 0.75;
        images[i].features.byte_histogram[16 + (i % 16)] = 0.25;

        images[i].features.ngrams = {
            1,
            2,
            2,
            static_cast<bsim::NGram>(100 + i),
            static_cast<bsim::NGram>(200 + (i % 5))
        };
    }

    return images;
}

void test_chunked_comparisons() {
    constexpr std::size_t image_count{40};
    constexpr std::size_t worker_count{4};
    constexpr std::size_t expected_pairs{780};

    const auto images = create_test_corpus(image_count);
    const auto results = bsim::compare_batch(images, worker_count);

    assert(results.size() == expected_pairs);

    std::size_t index{0};

    for (std::size_t i = 0; i < image_count; ++i) {
        for (std::size_t j = i + 1; j < image_count; ++j) {
            const auto expected = bsim::compare_binary_images(images[i], images[j]);
            const auto& actual = results[index];

            assert(actual.lhs_index == i);
            assert(actual.rhs_index == j);

            assert(std::abs(actual.similarity.cosine_score - expected.cosine_score) < 1e-12);
            assert(std::abs(actual.similarity.jaccard_score - expected.jaccard_score) < 1e-12);
            assert(std::abs(actual.similarity.combined_score - expected.combined_score) < 1e-12);

            ++index;
        }
    }

    assert(index == expected_pairs);
}

void test_worker_count_consistency() {
    const auto images = create_test_corpus(40);
    const auto baseline = bsim::compare_batch(images, 1);

    constexpr std::array<std::size_t, 4> worker_counts{2, 4, 8, 16};

    for (const auto worker_count : worker_counts) {
        const auto results = bsim::compare_batch(images, worker_count);

        assert(results.size() == baseline.size());

        for (std::size_t i = 0; i < baseline.size(); ++i) {
            assert(results[i].lhs_index == baseline[i].lhs_index);
            assert(results[i].rhs_index == baseline[i].rhs_index);

            assert(std::abs(results[i].similarity.cosine_score - baseline[i].similarity.cosine_score) < 1e-12);
            assert(std::abs(results[i].similarity.jaccard_score - baseline[i].similarity.jaccard_score) < 1e-12);
            assert(std::abs(results[i].similarity.combined_score - baseline[i].similarity.combined_score) < 1e-12);
        }
    }
}

void test_varying_corpus_sizes() {
    constexpr std::array<std::size_t, 7> corpus_sizes{
        2, 3, 8, 12, 16, 32, 65
    };

    for (const auto image_count : corpus_sizes) {
        const auto images = create_test_corpus(image_count);
        const auto results = bsim::compare_batch(images, 4);

        const std::size_t expected_pairs = (image_count * (image_count - 1)) / 2;

        assert(results.size() == expected_pairs);

        std::size_t index{0};

        for (std::size_t i = 0; i < image_count; ++i) {
            for (std::size_t j = i + 1; j < image_count; ++j) {
                assert(results[index].lhs_index == i);
                assert(results[index].rhs_index == j);

                ++index;
            }
        }

        assert(index == expected_pairs);
    }
}

std::vector<bsim::PairwiseSimilarity> create_ranked_baseline(const std::vector<bsim::BinaryImage>& images) {
    auto results = bsim::compare_batch(images, 1);

    std::stable_sort(results.begin(), results.end(), [](const auto& lhs, const auto& rhs) {
        const double lhs_score = lhs.similarity.combined_score;
        const double rhs_score = rhs.similarity.combined_score;

        if (std::isnan(lhs_score)) {
            return false;
        }

        if (std::isnan(rhs_score)) {
            return true;
        }

        return lhs_score > rhs_score;
    });

    return results;
}

void assert_matching_score(double actual, double expected) {
    if (std::isnan(expected)) {
        assert(std::isnan(actual));
    } else {
        assert(std::abs(actual - expected) < 1e-12);
    }
}

void assert_matching_results(const bsim::PairwiseSimilarity& actual, const bsim::PairwiseSimilarity& expected) {
    assert(actual.lhs_index == expected.lhs_index);
    assert(actual.rhs_index == expected.rhs_index);

    assert_matching_score(actual.similarity.cosine_score, expected.similarity.cosine_score);
    assert_matching_score(actual.similarity.jaccard_score, expected.similarity.jaccard_score);
    assert_matching_score(actual.similarity.combined_score, expected.similarity.combined_score);
}

void test_top_k_matches_full_comparison() {
    const auto images = create_test_corpus(40);
    const auto baseline = create_ranked_baseline(images);

    constexpr std::array<std::size_t, 8> limits{
        1, 5, 10, 64, 100, 779, 780, 1000
    };

    for (const auto limit : limits) {
        const auto results = bsim::compare_batch_top_k(images, 4, limit);

        assert(results.size() == std::min(limit, baseline.size()));

        for (std::size_t i = 0; i < results.size(); ++i) {
            assert_matching_results(results[i], baseline[i]);
        }
    }
}

void test_top_k_worker_count_consistency() {
    const auto images = create_test_corpus(65);
    const auto baseline = create_ranked_baseline(images);

    constexpr std::size_t top_k{100};

    constexpr std::array<std::size_t, 5> worker_counts{
        1, 2, 4, 8, 16
    };

    for (const auto worker_count : worker_counts) {
        const auto results = bsim::compare_batch_top_k(images, worker_count, top_k);

        assert(results.size() == top_k);

        for (std::size_t i = 0; i < results.size(); ++i) {
            assert_matching_results(results[i], baseline[i]);
        }
    }
}

void test_top_k_tied_scores() {
    std::vector<bsim::BinaryImage> images(10);

    for (auto& image : images) {
        image.features.byte_histogram[0] = 1.0;
        image.features.ngrams = {1, 2, 3};
    }

    constexpr std::size_t top_k{12};

    const auto baseline = create_ranked_baseline(images);

    constexpr std::array<std::size_t, 4> worker_counts{
        1, 2, 4, 8
    };

    for (const auto worker_count : worker_counts) {
        const auto results = bsim::compare_batch_top_k(images, worker_count, top_k);

        assert(results.size() == top_k);

        for (std::size_t i = 0; i < results.size(); ++i) {
            assert_matching_results(results[i], baseline[i]);

            assert(std::abs(results[i].similarity.combined_score - 1.0) < 1e-12);
        }
    }
}

void test_top_k_descending_order() {
    const auto images = create_test_corpus(40);
    const auto results = bsim::compare_batch_top_k(images, 4, 100);

    assert(results.size() == 100);

    for (std::size_t i = 1; i < results.size(); ++i) {
        assert(results[i - 1].similarity.combined_score >= results[i].similarity.combined_score);
    }
}

void test_top_k_empty_corpus() {
    const std::vector<bsim::BinaryImage> images;

    const auto results = bsim::compare_batch_top_k(images, 4, 100);

    assert(results.empty());
}

void test_top_k_single_image() {
    const std::vector<bsim::BinaryImage> images(1);

    const auto results = bsim::compare_batch_top_k(images, 4, 100);

    assert(results.empty());
}

void test_top_k_zero_limit() {
    const auto images = create_test_corpus(40);

    const auto results = bsim::compare_batch_top_k(images, 4, 0);

    assert(results.empty());
}

void test_top_k_zero_workers_rejected() {
    const auto images = create_test_corpus(10);

    bool threw{false};

    try {
        static_cast<void>(bsim::compare_batch_top_k(images, 0, 5));
    } catch (const std::invalid_argument&) {
        threw = true;
    }

    assert(threw);
}

void test_top_k_more_workers_than_comparisons() {
    const auto images = create_test_corpus(2);

    const auto results = bsim::compare_batch_top_k(images, 16, 100);

    assert(results.size() == 1);
    assert(results[0].lhs_index == 0);
    assert(results[0].rhs_index == 1);
}

void test_top_k_nan_scores() {
    std::vector<bsim::BinaryImage> images(4);

    for (auto& image : images) {
        image.features.byte_histogram[0] = 1.0;
        image.features.ngrams = {1, 2, 3};
    }

    images[0].features.byte_histogram[0] = std::numeric_limits<double>::quiet_NaN();

    const auto baseline = create_ranked_baseline(images);

    assert(baseline.size() == 6);

    for (std::size_t i = 0; i < 3; ++i) {
        assert(!std::isnan(baseline[i].similarity.combined_score));
    }

    for (std::size_t i = 3; i < baseline.size(); ++i) {
        assert(std::isnan(baseline[i].similarity.combined_score));
    }

    constexpr std::array<std::size_t, 4> limits{
        1, 3, 4, 6
    };

    for (const auto limit : limits) {
        const auto results = bsim::compare_batch_top_k(images, 4, limit);

        assert(results.size() == limit);

        for (std::size_t i = 0; i < results.size(); ++i) {
            assert_matching_results(results[i], baseline[i]);
        }
    }
}

int main() {
    test_batch_similarity();
    test_single_image();

    test_empty_corpus();
    test_zero_workers_rejected();
    test_more_workers_than_comparisons();
    test_chunked_comparisons();
    test_worker_count_consistency();
    test_varying_corpus_sizes();

    test_top_k_matches_full_comparison();
    test_top_k_worker_count_consistency();
    test_top_k_tied_scores();
    test_top_k_descending_order();
    test_top_k_empty_corpus();
    test_top_k_single_image();
    test_top_k_zero_limit();
    test_top_k_zero_workers_rejected();
    test_top_k_more_workers_than_comparisons();
    test_top_k_nan_scores();

    std::cout << "Batch similarity integration tests passed\n";

    return 0;
}