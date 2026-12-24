#include <bsim/similarity/similarity_engine.hpp>

#include <array>
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
#include <span>
#include <vector>

void test_identical_histograms() {
    std::array<double, 256> lhs{};
    std::array<double, 256> rhs{};

    lhs[0] = 0.5;
    lhs[1] = 0.5;

    rhs[0] = 0.5;
    rhs[1] = 0.5;

    const double similarity = bsim::cosine_similarity(lhs, rhs);

    assert(std::abs(similarity - 1.0) < 0.001);
}

void test_completely_different_histograms() {
    std::array<double, 256> lhs{};
    std::array<double, 256> rhs{};

    lhs[0] = 1.0;
    rhs[1] = 1.0;

    const double similarity = bsim::cosine_similarity(lhs, rhs);

    assert(std::abs(similarity) < 0.001);
}

void test_partial_similarity() {
    std::array<double, 256> lhs{};
    std::array<double, 256> rhs{};

    lhs[0] = 0.5;
    lhs[1] = 0.5;

    rhs[0] = 0.5;
    rhs[2] = 0.5;

    const double similarity = bsim::cosine_similarity(lhs, rhs);

    assert(similarity > 0.0);
    assert(similarity < 1.0);
}

void test_zero_vector() {
    std::array<double, 256> lhs{};
    std::array<double, 256> rhs{};

    rhs[0] = 1.0;

    const double similarity = bsim::cosine_similarity(lhs, rhs);

    assert(similarity == 0.0);
}

void test_jaccard_identical() {
    const std::array<bsim::NGram, 3> lhs{1, 2, 3};
    const std::array<bsim::NGram, 3> rhs{1, 2, 3};

    const double similarity = bsim::jaccard_similarity(lhs, rhs);

    assert(std::abs(similarity - 1.0) < 0.001);
}

void test_jaccard_no_overlap() {
    const std::array<bsim::NGram, 2> lhs{1, 2};
    const std::array<bsim::NGram, 2> rhs{3, 4};

    const double similarity = bsim::jaccard_similarity(lhs, rhs);

    assert(similarity == 0.0);
}

void test_jaccard_partial_overlap() {
    const std::array<bsim::NGram, 3> lhs{1, 2, 3};
    const std::array<bsim::NGram, 3> rhs{2, 3, 4};

    const double similarity = bsim::jaccard_similarity(lhs, rhs);

    assert(similarity > 0.0);
    assert(similarity < 1.0);
}

void test_jaccard_empty_input() {
    const std::span<const bsim::NGram> lhs{};
    const std::array<bsim::NGram, 2> rhs{1, 2};

    const double similarity = bsim::jaccard_similarity(lhs, rhs);

    assert(similarity == 0.0);
}

void test_compare_identical_binary_images() {
    bsim::BinaryImage lhs{};
    bsim::BinaryImage rhs{};

    lhs.features.byte_histogram[0] = 0.5;
    lhs.features.byte_histogram[1] = 0.5;

    rhs.features.byte_histogram[0] = 0.5;
    rhs.features.byte_histogram[1] = 0.5;

    lhs.features.ngrams = {1, 2, 3};
    rhs.features.ngrams = {1, 2, 3};

    const auto result = bsim::compare_binary_images(lhs, rhs);

    assert(std::abs(result.cosine_score - 1.0) < 0.001);
    assert(std::abs(result.jaccard_score - 1.0) < 0.001);
    assert(std::abs(result.combined_score - 1.0) < 0.001);
}

void test_compare_different_binary_images() {
    bsim::BinaryImage lhs{};
    bsim::BinaryImage rhs{};

    lhs.features.byte_histogram[0] = 1.0;
    rhs.features.byte_histogram[1] = 1.0;

    lhs.features.ngrams = {1, 2};
    rhs.features.ngrams = {3, 4};

    const auto result = bsim::compare_binary_images(lhs, rhs);

    assert(result.cosine_score == 0.0);
    assert(result.jaccard_score == 0.0);
    assert(result.combined_score == 0.0);
}

void test_compare_partial_binary_images() {
    bsim::BinaryImage lhs{};
    bsim::BinaryImage rhs{};

    lhs.features.byte_histogram[0] = 0.5;
    lhs.features.byte_histogram[1] = 0.5;

    rhs.features.byte_histogram[0] = 0.5;
    rhs.features.byte_histogram[2] = 0.5;

    lhs.features.ngrams = {1, 2, 3};
    rhs.features.ngrams = {2, 3, 4};

    const auto result = bsim::compare_binary_images(lhs, rhs);

    assert(result.cosine_score > 0.0);
    assert(result.cosine_score < 1.0);

    assert(result.jaccard_score > 0.0);
    assert(result.jaccard_score < 1.0);

    assert(result.combined_score > 0.0);
    assert(result.combined_score < 1.0);
}

void test_prepare_unique_ngrams() {
    const std::array<bsim::NGram, 8> input{5, 3, 1, 5, 2, 3, 4, 1};
    const std::vector<bsim::NGram> expected{1, 2, 3, 4, 5};

    const auto result = bsim::prepare_unique_ngrams(input);

    assert(result == expected);
}

void test_prepare_empty_ngrams() {
    const std::span<const bsim::NGram> input{};

    const auto result = bsim::prepare_unique_ngrams(input);

    assert(result.empty());
}

void test_prepare_identical_ngrams() {
    const std::array<bsim::NGram, 5> input{7, 7, 7, 7, 7};

    const auto result = bsim::prepare_unique_ngrams(input);

    assert(result.size() == 1);
    assert(result[0] == 7);
}

void test_prepare_ngram_boundaries() {
    constexpr auto maximum = std::numeric_limits<bsim::NGram>::max();

    const std::array<bsim::NGram, 5> input{maximum, 0, 1, maximum, 0};
    const std::vector<bsim::NGram> expected{0, 1, maximum};

    const auto result = bsim::prepare_unique_ngrams(input);

    assert(result == expected);
}

void test_jaccard_unsorted_inputs() {
    const std::array<bsim::NGram, 3> lhs{3, 1, 2};
    const std::array<bsim::NGram, 3> rhs{4, 3, 2};

    const double similarity = bsim::jaccard_similarity(lhs, rhs);

    assert(std::abs(similarity - 0.5) < 1e-12);
}

void test_jaccard_duplicate_ngrams() {
    const std::array<bsim::NGram, 6> lhs{1, 1, 2, 2, 3, 3};
    const std::array<bsim::NGram, 6> rhs{2, 2, 3, 3, 4, 4};

    const double similarity = bsim::jaccard_similarity(lhs, rhs);

    assert(std::abs(similarity - 0.5) < 1e-12);
}

void test_jaccard_prepared_identical() {
    const std::array<bsim::NGram, 4> lhs{1, 2, 3, 4};
    const std::array<bsim::NGram, 4> rhs{1, 2, 3, 4};

    const double similarity = bsim::jaccard_similarity_prepared(lhs, rhs);

    assert(std::abs(similarity - 1.0) < 1e-12);
}

void test_jaccard_prepared_no_overlap() {
    const std::array<bsim::NGram, 3> lhs{1, 3, 5};
    const std::array<bsim::NGram, 3> rhs{2, 4, 6};

    const double similarity = bsim::jaccard_similarity_prepared(lhs, rhs);

    assert(similarity == 0.0);
}

void test_jaccard_prepared_partial_overlap() {
    const std::array<bsim::NGram, 4> lhs{1, 2, 3, 4};
    const std::array<bsim::NGram, 4> rhs{3, 4, 5, 6};

    const double similarity = bsim::jaccard_similarity_prepared(lhs, rhs);

    assert(std::abs(similarity - (2.0 / 6.0)) < 1e-12);
}

void test_jaccard_prepared_empty_inputs() {
    const std::span<const bsim::NGram> empty{};
    const std::array<bsim::NGram, 3> values{1, 2, 3};

    assert(bsim::jaccard_similarity_prepared(empty, values) == 0.0);
    assert(bsim::jaccard_similarity_prepared(values, empty) == 0.0);
    assert(bsim::jaccard_similarity_prepared(empty, empty) == 0.0);
}

void test_jaccard_prepared_different_sizes() {
    const std::array<bsim::NGram, 2> lhs{2, 4};
    const std::array<bsim::NGram, 5> rhs{1, 2, 3, 4, 5};

    const double similarity = bsim::jaccard_similarity_prepared(lhs, rhs);

    assert(std::abs(similarity - 0.4) < 1e-12);
}

void test_jaccard_symmetry() {
    const std::array<bsim::NGram, 3> lhs{1, 2, 3};
    const std::array<bsim::NGram, 5> rhs{2, 3, 4, 5, 6};

    const double forward = bsim::jaccard_similarity_prepared(lhs, rhs);
    const double reverse = bsim::jaccard_similarity_prepared(rhs, lhs);

    assert(std::abs(forward - reverse) < 1e-12);
    assert(std::abs(forward - (2.0 / 6.0)) < 1e-12);
}

void test_prepared_jaccard_consistency() {
    const std::array<bsim::NGram, 6> lhs{3, 1, 2, 3, 4, 1};
    const std::array<bsim::NGram, 6> rhs{6, 4, 2, 5, 4, 6};

    const auto lhs_prepared = bsim::prepare_unique_ngrams(lhs);
    const auto rhs_prepared = bsim::prepare_unique_ngrams(rhs);

    const double original = bsim::jaccard_similarity(lhs, rhs);
    const double prepared = bsim::jaccard_similarity_prepared(lhs_prepared, rhs_prepared);

    assert(std::abs(original - prepared) < 1e-12);
    assert(std::abs(prepared - (2.0 / 6.0)) < 1e-12);
}

void test_prepared_binary_image_consistency() {
    bsim::BinaryImage lhs{};
    bsim::BinaryImage rhs{};

    lhs.features.byte_histogram[0] = 0.5;
    lhs.features.byte_histogram[1] = 0.5;

    rhs.features.byte_histogram[0] = 0.5;
    rhs.features.byte_histogram[2] = 0.5;

    lhs.features.ngrams = {3, 2, 1, 2, 3};
    rhs.features.ngrams = {4, 3, 2, 4, 2};

    const auto lhs_prepared = bsim::prepare_unique_ngrams(lhs.features.ngrams);
    const auto rhs_prepared = bsim::prepare_unique_ngrams(rhs.features.ngrams);

    const auto original = bsim::compare_binary_images(lhs, rhs);

    const auto prepared = bsim::compare_binary_images_prepared(
        lhs,
        rhs,
        lhs_prepared,
        rhs_prepared
    );

    assert(std::abs(original.cosine_score - prepared.cosine_score) < 1e-12);
    assert(std::abs(original.jaccard_score - prepared.jaccard_score) < 1e-12);
    assert(std::abs(original.combined_score - prepared.combined_score) < 1e-12);

    assert(std::abs(prepared.cosine_score - 0.5) < 1e-12);
    assert(std::abs(prepared.jaccard_score - 0.5) < 1e-12);
    assert(std::abs(prepared.combined_score - 0.5) < 1e-12);
}

void test_compare_empty_ngrams() {
    bsim::BinaryImage lhs{};
    bsim::BinaryImage rhs{};

    lhs.features.byte_histogram[0] = 1.0;
    rhs.features.byte_histogram[0] = 1.0;

    rhs.features.ngrams = {1, 2, 3};

    const auto result = bsim::compare_binary_images(lhs, rhs);

    assert(std::abs(result.cosine_score - 1.0) < 1e-12);
    assert(result.jaccard_score == 0.0);
    assert(std::abs(result.combined_score - 0.5) < 1e-12);
}

int main() {
    test_identical_histograms();
    test_completely_different_histograms();
    test_partial_similarity();
    test_zero_vector();
    test_jaccard_identical();
    test_jaccard_no_overlap();
    test_jaccard_partial_overlap();
    test_jaccard_empty_input();
    test_compare_identical_binary_images();
    test_compare_different_binary_images();
    test_compare_partial_binary_images();

    test_prepare_unique_ngrams();
    test_prepare_empty_ngrams();
    test_prepare_identical_ngrams();
    test_prepare_ngram_boundaries();
    test_jaccard_unsorted_inputs();
    test_jaccard_duplicate_ngrams();
    test_jaccard_prepared_identical();
    test_jaccard_prepared_no_overlap();
    test_jaccard_prepared_partial_overlap();
    test_jaccard_prepared_empty_inputs();
    test_jaccard_prepared_different_sizes();
    test_jaccard_symmetry();
    test_prepared_jaccard_consistency();
    test_prepared_binary_image_consistency();
    test_compare_empty_ngrams();

    std::cout << "Similarity tests passed\n";

    return 0;
}