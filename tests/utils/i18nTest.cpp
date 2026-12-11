#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

#include "utils/i18n.hpp"

namespace fs = std::filesystem;

class I18nTest : public ::testing::Test
{
protected:
	void SetUp() override
	{
		const auto uniqueSuffix = std::to_string(
			std::chrono::steady_clock::now().time_since_epoch().count()
		);
		m_tempDir = fs::temp_directory_path() / ("tb_i18n_test_" + uniqueSuffix);
		fs::create_directories(m_tempDir);

		WriteLocaleFile("en", R"({
			"common": {
				"save": "Save",
				"cancel": "Cancel"
			},
			"errors": {
				"generic": "An unknown error occurred. Open an issue at {{url}}",
				"only_in_en": "English only fallback string"
			},
			"transactions": {
				"count_one": "{{count}} transaction in {{book}}",
				"count_other": "{{count}} transactions in {{book}}"
			}
		})");

		WriteLocaleFile("it", R"({
			"common": {
				"save": "Salva",
				"cancel": "Annulla"
			},
			"errors": {
				"generic": "Errore sconosciuto. Apri una segnalazione su {{url}}"
			},
			"transactions": {
				"count_one": "{{count}} transazione in {{book}}",
				"count_other": "{{count}} transazioni in {{book}}"
			}
		})");
	}

	void TearDown() override
	{
		std::error_code ec;
		fs::remove_all(m_tempDir, ec);
	}

	void WriteLocaleFile(std::string_view lang, std::string_view content) const
	{
		const fs::path filePath = m_tempDir / (std::string(lang) + ".json");
		std::ofstream out(filePath, std::ios::trunc);
		ASSERT_TRUE(out.is_open()) << "Failed to create test locale file: " << filePath;
		out << content;
	}

	fs::path m_tempDir;
};

TEST_F(I18nTest, LoadsDefaultFallbackLanguageOnConstruction)
{
	tb::utils::i18n loc(m_tempDir, "en");

	EXPECT_EQ(loc.GetCurrentLanguage(), "en");
	EXPECT_EQ(loc.GetFallbackLanguage(), "en");
	EXPECT_EQ(loc.GetText("common.save"), "Save");
	EXPECT_EQ(loc["common.cancel"], "Cancel");
}

TEST_F(I18nTest, SwitchesLanguageAndResolvesKeys)
{
	tb::utils::i18n loc(m_tempDir, "en");

	ASSERT_TRUE(loc.LoadLanguage("it"));
	EXPECT_EQ(loc.GetCurrentLanguage(), "it");
	EXPECT_EQ(loc.GetText("common.save"), "Salva");
	EXPECT_EQ(loc["common.cancel"], "Annulla");
}

TEST_F(I18nTest, FallsBackToDefaultLanguageWhenKeyIsMissingInActiveLocale)
{
	tb::utils::i18n loc(m_tempDir, "en");
	ASSERT_TRUE(loc.LoadLanguage("it"));

	EXPECT_TRUE(loc.HasKey("errors.only_in_en"));
	EXPECT_EQ(loc.GetText("errors.only_in_en"), "English only fallback string");
}

TEST_F(I18nTest, ReturnsSentinelWhenKeyDoesNotExistAnywhere)
{
	tb::utils::i18n loc(m_tempDir, "en");

	EXPECT_FALSE(loc.HasKey("non.existent.key"));
	EXPECT_EQ(loc.GetText("non.existent.key"), "[MISSING_KEY]");
}

TEST_F(I18nTest, FailsGracefullyOnMissingOrMalformedLocaleFiles)
{
	WriteLocaleFile("broken", "{ invalid json : [");

	tb::utils::i18n loc(m_tempDir, "en");

	EXPECT_FALSE(loc.LoadLanguage(""));
	EXPECT_FALSE(loc.LoadLanguage("fr"));
	EXPECT_FALSE(loc.LoadLanguage("broken"));

	// Active language and texts remain intact after failed load
	EXPECT_EQ(loc.GetCurrentLanguage(), "en");
	EXPECT_EQ(loc.GetText("common.save"), "Save");
}

TEST_F(I18nTest, FormatsPlaceholdersProperly)
{
	tb::utils::i18n loc(m_tempDir, "en");

	const std::string formattedEn = loc.Format(
		"errors.generic",
		{ { "url", "https://github.com/denny0754/tiny-budget/issues" } }
	);
	EXPECT_EQ(
		formattedEn,
		"An unknown error occurred. Open an issue at https://github.com/denny0754/tiny-budget/issues"
	);

	ASSERT_TRUE(loc.LoadLanguage("it"));
	const std::string formattedIt = loc.Format(
		"errors.generic",
		{ { "url", "https://github.com/denny0754/tiny-budget/issues" } }
	);
	EXPECT_EQ(
		formattedIt,
		"Errore sconosciuto. Apri una segnalazione su https://github.com/denny0754/tiny-budget/issues"
	);
}

TEST_F(I18nTest, ResolvesSingularAndPluralFormsWithExtraParams)
{
	tb::utils::i18n loc(m_tempDir, "en");

	EXPECT_EQ(
		loc.GetPlural("transactions.count", 0, { { "book", "Personal" } }),
		"0 transactions in Personal"
	);
	EXPECT_EQ(
		loc.GetPlural("transactions.count", 1, { { "book", "Personal" } }),
		"1 transaction in Personal"
	);
	EXPECT_EQ(
		loc.GetPlural("transactions.count", 42, { { "book", "Personal" } }),
		"42 transactions in Personal"
	);

	ASSERT_TRUE(loc.LoadLanguage("it"));
	EXPECT_EQ(
		loc.GetPlural("transactions.count", 1, { { "book", "Personale" } }),
		"1 transazione in Personale"
	);
	EXPECT_EQ(
		loc.GetPlural("transactions.count", 5, { { "book", "Personale" } }),
		"5 transazioni in Personale"
	);
}

TEST_F(I18nTest, ListsAvailableLanguagesFromDirectory)
{
	// Non-JSON file should be ignored
	{
		std::ofstream readme(m_tempDir / "README.txt");
		readme << "ignore me";
	}

	tb::utils::i18n loc(m_tempDir, "en");
	auto langs = loc.GetAvailableLanguages();
	std::sort(langs.begin(), langs.end());

	ASSERT_EQ(langs.size(), 2u);
	EXPECT_EQ(langs[0], "en");
	EXPECT_EQ(langs[1], "it");
}

TEST_F(I18nTest, RefreshesAvailableLanguagesOnReload)
{
	tb::utils::i18n loc(m_tempDir, "en");
	ASSERT_EQ(loc.AvailableLanguages().size(), 2u);

	WriteLocaleFile("fr", R"({"common":{"save":"Enregistrer"}})");
	EXPECT_EQ(loc.AvailableLanguages().size(), 2u);

	ASSERT_TRUE(loc.Reload());
	EXPECT_EQ(loc.AvailableLanguages().size(), 3u);
}

TEST_F(I18nTest, ReloadsModifiedFilesFromDisk)
{
	tb::utils::i18n loc(m_tempDir, "en");
	ASSERT_TRUE(loc.LoadLanguage("it"));
	EXPECT_EQ(loc.GetText("common.save"), "Salva");

	WriteLocaleFile("it", R"({
		"common": {
			"save": "Registra"
		}
	})");

	ASSERT_TRUE(loc.Reload());
	EXPECT_EQ(loc.GetText("common.save"), "Registra");
}

TEST_F(I18nTest, UpdatesFallbackLanguageDynamically)
{
	tb::utils::i18n loc(m_tempDir, "en");
	ASSERT_TRUE(loc.LoadLanguage("it"));

	loc.SetFallbackLanguage("nonexistent");
	EXPECT_EQ(loc.GetFallbackLanguage(), "nonexistent");
	EXPECT_EQ(loc.GetText("errors.only_in_en"), "[MISSING_KEY]");

	loc.SetFallbackLanguage("en");
	EXPECT_EQ(loc.GetText("errors.only_in_en"), "English only fallback string");
}

#ifndef NDEBUG
TEST_F(I18nTest, ReportsMissingKeysRelativeToFallbackInDebug)
{
	tb::utils::i18n loc(m_tempDir, "en");
	ASSERT_TRUE(loc.LoadLanguage("it"));

	const auto missing = loc.GetMissingKeys();
	ASSERT_EQ(missing.size(), 1u);
	EXPECT_EQ(missing[0], "errors.only_in_en");
}
#endif