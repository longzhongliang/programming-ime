#include "core/intent_classifier.h"
#include "core/pinyin_engine.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string_view>

namespace {

int failures = 0;

void expect(bool condition, std::string_view expression, std::string_view test_name) {
    if (!condition) {
        std::cerr << "FAIL " << test_name << ": " << expression << '\n';
        ++failures;
    }
}

const code_first_pinyin::PinyinEngine& load_engine() {
    static const auto engine = code_first_pinyin::PinyinEngine::LoadFromTsv(
        std::filesystem::path("assets/pinyin_open_source.tsv"));
    return engine;
}

void test_known_phrase_ranks_first() {
    const auto& engine = load_engine();
    const auto candidates = engine.Lookup("nihao");

    const bool has_candidates = !candidates.empty();
    expect(has_candidates, "nihao has candidates", "known phrase");
    if (has_candidates) {
        expect(candidates.front().text == "你好", "full phrase ranks first", "known phrase");
    }
    expect(candidates.size() <= 9, "candidate list is limited to nine", "known phrase");
}

void test_invalid_reading_has_no_candidates() {
    const auto& engine = load_engine();

    expect(!engine.CanParse("notpinyin"), "invalid reading cannot be parsed", "invalid reading");
    expect(engine.Lookup("notpinyin").empty(), "invalid reading has no candidates", "invalid reading");
}

void test_partial_readings_are_recognized_without_becoming_candidates() {
    const auto& engine = load_engine();

    expect(engine.HasReadingPrefix("n"), "first letter is a plausible prefix", "reading prefix");
    expect(engine.HasReadingPrefix("nih"), "partial nihao is a plausible prefix", "reading prefix");
    expect(engine.HasReadingPrefix("zhongg"), "partial zhongguo is plausible", "reading prefix");
    expect(!engine.HasReadingPrefix("getuser"), "code-like token is not a dictionary prefix", "reading prefix");
    expect(engine.Lookup("nih").empty(), "partial prefix is not selectable yet", "reading prefix");
    expect(engine.CanParse("ninihao"),
           "segmented reading remains selectable without a full phrase entry", "reading prefix");
}

void test_open_source_dictionary_covers_common_phrases() {
    const auto& engine = load_engine();

    const auto first_text_is = [&](std::string_view reading, std::string_view text) {
        const auto candidates = engine.Lookup(reading);
        return !candidates.empty() && candidates.front().text == text;
    };

    expect(first_text_is("zhongguo", "中国"), "zhongguo ranks 中国 first", "open dictionary");
    expect(first_text_is("shurufa", "输入法"), "shurufa ranks 输入法 first", "open dictionary");
    expect(first_text_is("wangluo", "网络"), "wangluo ranks 网络 first", "open dictionary");
}

void test_automatic_mode_rejects_code_shapes() {
    const auto& engine = load_engine();

    expect(!code_first_pinyin::IntentClassifier::ShouldOfferCandidates(
               "getUser", true, code_first_pinyin::InputMode::Automatic),
           "camel case is code-like", "automatic classifier");
    expect(!code_first_pinyin::IntentClassifier::ShouldOfferCandidates(
               "user_id", true, code_first_pinyin::InputMode::Automatic),
           "underscore is code-like", "automatic classifier");
    expect(!code_first_pinyin::IntentClassifier::ShouldOfferCandidates(
               "port3000", true, code_first_pinyin::InputMode::Automatic),
           "adjacent digit is code-like", "automatic classifier");
    expect(!code_first_pinyin::IntentClassifier::ShouldOfferCandidates(
               "https://x", true, code_first_pinyin::InputMode::Automatic),
           "URL is code-like", "automatic classifier");
}

void test_manual_mode_keeps_valid_pinyin_but_not_invalid_text() {
    const auto& engine = load_engine();

    expect(code_first_pinyin::IntentClassifier::ShouldOfferCandidates(
               "nihao", engine.CanParse("nihao"), code_first_pinyin::InputMode::Manual),
           "manual mode accepts valid pinyin", "manual classifier");
    expect(!code_first_pinyin::IntentClassifier::ShouldOfferCandidates(
               "notpinyin", engine.CanParse("notpinyin"), code_first_pinyin::InputMode::Manual),
           "manual mode rejects invalid pinyin", "manual classifier");
}

void test_cursor_returns_stable_second_page_and_ends() {
    const auto dictionary = std::filesystem::temp_directory_path() / "code_first_pinyin_cursor_test.tsv";
    {
        std::ofstream file(dictionary);
        file << "a\tcharlie\t10\n";
        file << "a\talpha\t20\n";
        file << "a\tbeta\t20\n";
        file << "a\talpha\t1\n";
        file << "a\tdelta\t5\n";
    }
    const auto engine = code_first_pinyin::PinyinEngine::LoadFromTsv(dictionary);
    std::filesystem::remove(dictionary);

    auto cursor = engine.StartLookup("a");
    const auto first = cursor.NextPage(2);
    const auto second = cursor.NextPage(2);
    const auto previous = cursor.PreviousPage();
    const auto resumed = cursor.NextPage(2);
    const auto exhausted = cursor.NextPage(2);

    expect(first.candidates.size() == 2, "first page has two candidates", "cursor paging");
    expect(first.candidates.size() == 2 && first.candidates[0].text == "alpha" &&
               first.candidates[1].text == "beta",
           "score ties use stable text ordering", "cursor paging");
    expect(first.has_more, "first page reports a following page", "cursor paging");
    expect(second.candidates.size() == 2, "second page contains remaining candidates", "cursor paging");
    expect(second.candidates.size() == 2 && second.candidates[0].text == "charlie" &&
               second.candidates[1].text == "delta",
           "second page continues without duplicates", "cursor paging");
    expect(!second.has_more, "last page reports termination", "cursor paging");
    expect(previous.candidates.size() == 2 && previous.candidates[0].text == "alpha" &&
               previous.has_more,
           "previous page is available without a new lookup", "cursor paging");
    expect(resumed.candidates.size() == 2 && resumed.candidates[0].text == "charlie" &&
               !resumed.has_more,
           "forward navigation reuses the stable cursor page", "cursor paging");
    expect(exhausted.candidates.empty() && !exhausted.has_more,
           "cursor remains terminated after the last page", "cursor paging");
}

void test_first_page_does_not_materialize_cartesian_product() {
    const auto dictionary =
        std::filesystem::temp_directory_path() / "code_first_pinyin_lazy_cursor_test.tsv";
    {
        std::ofstream file(dictionary);
        for (int index = 0; index < 1000; ++index) {
            file << "a\tA" << std::setw(4) << std::setfill('0') << index << "\t10\n";
            file << "b\tB" << std::setw(4) << std::setfill('0') << index << "\t10\n";
        }
    }
    const auto engine = code_first_pinyin::PinyinEngine::LoadFromTsv(dictionary);
    std::filesystem::remove(dictionary);

    auto cursor = engine.StartLookup("ab");
    const auto first = cursor.NextPage(9);
    const auto second = cursor.NextPage(9);

    expect(first.candidates.size() == 9, "first page is filled", "lazy cursor");
    expect(!first.candidates.empty() && first.candidates.front().text == "A0000B0000",
           "equal-score paths retain lexical ordering", "lazy cursor");
    expect(first.has_more, "large search reports another page", "lazy cursor");
    expect(!second.candidates.empty() && second.candidates.front().text == "A0000B0009",
           "second page continues the exact lexical order", "lazy cursor");
    expect(cursor.explored_state_count() <= 64,
           "two pages expand bounded states instead of one million products",
           "lazy cursor");
}

void test_reported_nihao_typing_sequence_stays_bounded() {
    const auto& engine = load_engine();
    for (const auto reading : {"n", "ni", "nih", "niha", "nihao"}) {
        auto cursor = engine.StartLookup(reading);
        (void)cursor.NextPage(9);
        expect(cursor.explored_state_count() <= 2048,
               "each nihao prefix has bounded synchronous search work", "nihao responsiveness");
    }
}

}  // namespace

int main() {
    test_known_phrase_ranks_first();
    test_invalid_reading_has_no_candidates();
    test_partial_readings_are_recognized_without_becoming_candidates();
    test_open_source_dictionary_covers_common_phrases();
    test_automatic_mode_rejects_code_shapes();
    test_manual_mode_keeps_valid_pinyin_but_not_invalid_text();
    test_cursor_returns_stable_second_page_and_ends();
    test_first_page_does_not_materialize_cartesian_product();
    test_reported_nihao_typing_sequence_stays_bounded();

    if (failures == 0) {
        std::cout << "All pinyin-engine tests passed.\n";
        return EXIT_SUCCESS;
    }

    std::cerr << failures << " pinyin-engine test assertion(s) failed.\n";
    return EXIT_FAILURE;
}
