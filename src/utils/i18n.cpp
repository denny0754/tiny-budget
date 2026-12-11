#include "utils/i18n.hpp"
#include "utils/Logger.hpp"

#include <fstream>
#include <utility>
#include <nlohmann/json.hpp>

namespace tb::utils
{

i18n::i18n(
	std::filesystem::path localesDir,
	std::string fallbackLang
)
	: m_localesDir(std::move(localesDir))
	, m_fallbackLang(std::move(fallbackLang))
{

	TB_LOG_CORE_INF("Initializing i18n with: localesPath=\"{}\"; fallbackLang=\"{}\"", m_localesDir, m_fallbackLang);
	if (!m_fallbackLang.empty())
	{
		LoadFileIntoMap(m_fallbackLang, m_fallbackTexts);
		m_currentLang = m_fallbackLang;
		m_texts = m_fallbackTexts;
	}
	RefreshAvailableLanguages();
}

bool i18n::LoadLanguage(std::string_view lang)
{
	TB_LOG_CORE_INF("Loading language: {}", lang);
	if (lang.empty())
	{
		return false;
	}

	if (lang == m_fallbackLang && !m_fallbackTexts.empty())
	{
		m_currentLang = std::string(lang);
		m_texts = m_fallbackTexts;
		return true;
	}

	TextMap loaded;
	if (!LoadFileIntoMap(lang, loaded))
	{
		return false;
	}

	m_currentLang = std::string(lang);
	m_texts = std::move(loaded);
	return true;
}

bool i18n::Reload()
{
	TB_LOG_CORE_INF("Reloading texts...");
	RefreshAvailableLanguages();
	if (!m_fallbackLang.empty())
	{
		TextMap reloadedFallback;
		if (LoadFileIntoMap(m_fallbackLang, reloadedFallback))
		{
			TB_LOG_CORE_INF("Texts reloaded using fallback language: {}", m_fallbackLang);
			m_fallbackTexts = std::move(reloadedFallback);
		}
	}

	if (m_currentLang.empty())
	{
		return false;
	}

	return LoadLanguage(m_currentLang);
}

const std::string& i18n::GetCurrentLanguage() const noexcept
{
	return m_currentLang;
}

const std::string& i18n::GetFallbackLanguage() const noexcept
{
	return m_fallbackLang;
}

void i18n::SetFallbackLanguage(std::string_view lang)
{
	m_fallbackLang = std::string(lang);
	m_fallbackTexts.clear();

	if (!m_fallbackLang.empty())
	{
		LoadFileIntoMap(m_fallbackLang, m_fallbackTexts);
	}
}

std::vector<std::string> i18n::GetAvailableLanguages() const
{
	return m_availableLanguages;
}

const std::vector<std::string>& i18n::AvailableLanguages() const noexcept
{
	return m_availableLanguages;
}

void i18n::RefreshAvailableLanguages()
{
	m_availableLanguages.clear();

	std::error_code ec;
	if (!std::filesystem::exists(m_localesDir, ec) || !std::filesystem::is_directory(m_localesDir, ec))
	{
		return;
	}

	for (const auto& entry : std::filesystem::directory_iterator(m_localesDir, ec))
	{
		if (ec)
		{
			break;
		}

		if (entry.is_regular_file(ec) && entry.path().extension() == ".json")
		{
			m_availableLanguages.push_back(entry.path().stem().string());
		}
	}
}

bool i18n::HasKey(std::string_view key) const
{
	return m_texts.contains(key) || m_fallbackTexts.contains(key);
}

const std::string& i18n::GetText(std::string_view key) const
{
	static const std::string kMissingKey = "[MISSING_KEY]";

	if (const auto it = m_texts.find(key); it != m_texts.end())
	{
		return it->second;
	}

	if (const auto fallbackIt = m_fallbackTexts.find(key); fallbackIt != m_fallbackTexts.end())
	{
		return fallbackIt->second;
	}

	TB_LOG_CORE_WRN("Missing text key: {}.", key);
	return kMissingKey;
}

std::size_t i18n::TransparentStringHash::operator()(std::string_view value) const noexcept
{
	return std::hash<std::string_view>{}(value);
}

const std::string& i18n::operator[](std::string_view key) const
{
	return GetText(key);
}

std::string i18n::Format(std::string_view key, ParamList params) const
{
	const std::string& raw = GetText(key);
	return Interpolate(raw, params);
}

std::string i18n::GetPlural(
	std::string_view baseKey,
	std::int64_t count,
	ParamList extraParams
) const
{
	std::string fullKey(baseKey);
	fullKey += (count == 1) ? "_one" : "_other";

	const std::string countStr = std::to_string(count);
	std::string result = Interpolate(GetText(fullKey), { { "count", countStr } });

	if (extraParams.size() > 0)
	{
		result = Interpolate(result, extraParams);
	}

	return result;
}

#ifndef NDEBUG
std::vector<std::string> i18n::GetMissingKeys() const
{
	std::vector<std::string> missing;
	missing.reserve(m_fallbackTexts.size());

	for (const auto& [key, _] : m_fallbackTexts)
	{
		if (!m_texts.contains(key))
		{
			missing.push_back(key);
		}
	}

	return missing;
}
#endif

bool i18n::LoadFileIntoMap(std::string_view lang, TextMap& outMap) const
{
	const std::filesystem::path filePath = m_localesDir / (std::string(lang) + ".json");

	std::error_code ec;
	if (!std::filesystem::exists(filePath, ec) || !std::filesystem::is_regular_file(filePath, ec))
	{
		return false;
	}

	std::ifstream file(filePath);
	if (!file.is_open())
	{
		return false;
	}

	nlohmann::json parsed = nlohmann::json::parse(file, nullptr, false);
	if (parsed.is_discarded() || !parsed.is_object())
	{
		return false;
	}

	TextMap tempMap;
	FlattenJson(parsed, "", tempMap);

	outMap = std::move(tempMap);
	return true;
}

void i18n::FlattenJson(
	const nlohmann::json& node,
	const std::string& prefix,
	TextMap& outMap
)
{
	if (node.is_object())
	{
		for (const auto& [key, value] : node.items())
		{
			const std::string nextPrefix = prefix.empty() ? key : (prefix + "." + key);
			FlattenJson(value, nextPrefix, outMap);
		}
	}
	else if (node.is_string() && !prefix.empty())
	{
		outMap[prefix] = node.get<std::string>();
	}
}

std::string i18n::Interpolate(std::string_view templateStr, ParamList params)
{
	std::string result(templateStr);

	for (const auto& [placeholder, value] : params)
	{
		const std::string token = "{{" + std::string(placeholder) + "}}";
		std::size_t pos = 0;

		while ((pos = result.find(token, pos)) != std::string::npos)
		{
			result.replace(pos, token.length(), value);
			pos += value.length();
		}
	}

	return result;
}

} // namespace tb::utils