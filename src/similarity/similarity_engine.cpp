#include <bsim/similarity/similarity_engine.hpp>

#include <algorithm>
#include <cmath>
#include <vector>


namespace bsim {

double cosine_similarity(const std::array<double, 256>& lhs, const std::array<double, 256>& rhs) noexcept {
    double dot_product = 0.0;
    double lhs_magnitude = 0.0;
    double rhs_magnitude = 0.0;

    for (auto i{0uz}; i < lhs.size(); ++i) {
        dot_product += lhs[i] * rhs[i];
        lhs_magnitude += lhs[i] * lhs[i];
        rhs_magnitude += rhs[i] * rhs[i];
    }

    if (lhs_magnitude == 0.0 || rhs_magnitude == 0.0) {
        return 0.0;
    }

    return dot_product / (std::sqrt(lhs_magnitude) * std::sqrt(rhs_magnitude));
}

std::vector<NGram> prepare_unique_ngrams(std::span<const NGram> ngrams) {
    std::vector<NGram> prepared{ngrams.begin(), ngrams.end()};

    std::sort(prepared.begin(), prepared.end());

    prepared.erase(
        std::unique(prepared.begin(), prepared.end()),
        prepared.end()
    );

    return prepared;
}

double jaccard_similarity_prepared(std::span<const NGram> lhs, std::span<const NGram> rhs) noexcept {
    if (lhs.empty() || rhs.empty()) {
        return 0.0;
    }

    std::size_t i{0};
    std::size_t j{0};
    std::size_t intersection_count{0};

    while (i < lhs.size() && j < rhs.size()) {
        if (lhs[i] == rhs[j]) {
            ++intersection_count;
            ++i;
            ++j;
        } else if (lhs[i] < rhs[j]) {
            ++i;
        } else {
            ++j;
        }
    }

    const std::size_t union_count = lhs.size() + rhs.size() - intersection_count;

    return static_cast<double>(intersection_count) / static_cast<double>(union_count);
}

double jaccard_similarity(std::span<const NGram> lhs, std::span<const NGram> rhs) {
    if (lhs.empty() || rhs.empty()) {
        return 0.0;
    }

    const auto lhs_prepared = prepare_unique_ngrams(lhs);
    const auto rhs_prepared = prepare_unique_ngrams(rhs);

    return jaccard_similarity_prepared(lhs_prepared, rhs_prepared);
}

SimilarityResult compare_binary_images_prepared(const BinaryImage& lhs, const BinaryImage& rhs, std::span<const NGram> lhs_ngrams, std::span<const NGram> rhs_ngrams) noexcept {
    SimilarityResult result{};

    result.cosine_score = cosine_similarity(
        lhs.features.byte_histogram,
        rhs.features.byte_histogram
    );

    result.jaccard_score = jaccard_similarity_prepared(
        lhs_ngrams,
        rhs_ngrams
    );

    result.combined_score = (result.cosine_score + result.jaccard_score) / 2.0;

    return result;
}

SimilarityResult compare_binary_images(const BinaryImage& lhs, const BinaryImage& rhs) {
    if (lhs.features.ngrams.empty() || rhs.features.ngrams.empty()) {
        return compare_binary_images_prepared(lhs, rhs, {}, {});
    }

    const auto lhs_ngrams = prepare_unique_ngrams(lhs.features.ngrams);
    const auto rhs_ngrams = prepare_unique_ngrams(rhs.features.ngrams);

    return compare_binary_images_prepared(lhs, rhs, lhs_ngrams, rhs_ngrams);
}

} // namespace bsim