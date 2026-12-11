#ifndef TB_UTILS_I18N_HPP
#define TB_UTILS_I18N_HPP

#include <cstdint>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <nlohmann/json_fwd.hpp>

namespace tb::utils
{

class i18n
{
public:
	using Param = std::pair<std::string_view, std::string_view>;
	using ParamList = std::initializer_list<Param>;

	explicit i18n(
		std::filesystem::path localesDir = "locales",
		std::string fallbackLang = "en"
	);

	~i18n() = default;

	i18n(const i18n&) = delete;
	i18n& operator=(const i18n&) = delete;
	i18n(i18n&&) noexcept = default;
	i18n& operator=(i18n&&) noexcept = default;

	// Language loading & state
	bool LoadLanguage(std::string_view lang);
	bool Reload();

	[[nodiscard]] const std::string& GetCurrentLanguage() const noexcept;
	[[nodiscard]] const std::string& GetFallbackLanguage() const noexcept;
	void SetFallbackLanguage(std::string_view lang);

	[[nodiscard]] std::vector<std::string> GetAvailableLanguages() const;
	[[nodiscard]] const std::vector<std::string>& AvailableLanguages() const noexcept;
	[[nodiscard]] bool HasKey(std::string_view key) const;

	// Lookup (returns raw reference; avoids allocations on static strings)
	[[nodiscard]] const std::string& GetText(std::string_view key) const;
	[[nodiscard]] const std::string& operator[](std::string_view key) const;

	// Formatted & pluralized lookup (returns new string with {{var}} replaced)
	[[nodiscard]] std::string Format(std::string_view key, ParamList params) const;
	[[nodiscard]] std::string GetPlural(
		std::string_view baseKey,
		std::int64_t count,
		ParamList extraParams = {}
	) const;

#ifndef NDEBUG
	// Returns keys present in fallback language but missing in active language
	[[nodiscard]] std::vector<std::string> GetMissingKeys() const;
#endif

private:
	struct TransparentStringHash
	{
		using is_transparent = void;
		std::size_t operator()(std::string_view value) const noexcept;
	};

	using TextMap = std::unordered_map<std::string, std::string, TransparentStringHash, std::equal_to<>>;

	bool LoadFileIntoMap(std::string_view lang, TextMap& outMap) const;
	void RefreshAvailableLanguages();
	static void FlattenJson(
		const nlohmann::json& node,
		const std::string& prefix,
		TextMap& outMap
	);
	static std::string Interpolate(std::string_view templateStr, ParamList params);

	std::filesystem::path m_localesDir;
	std::string m_currentLang;
	std::string m_fallbackLang;

	TextMap m_texts;
	TextMap m_fallbackTexts;
	std::vector<std::string> m_availableLanguages;
};

} // namespace tb::utils

#endif // TB_UTILS_I18N_HPP