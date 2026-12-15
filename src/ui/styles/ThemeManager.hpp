#ifndef TB_UI_STYLES_THEME_MANAGER_HPP
#define TB_UI_STYLES_THEME_MANAGER_HPP

#include <filesystem>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include <imgui.h>
#include <nlohmann/json_fwd.hpp>

namespace tb::ui
{

struct ThemeMetadata
{
	std::string name;
	std::string description;
	std::string author;
}; // st ThemeMetadata

/**
 * @brief RAII style guard holding pre-compiled ImGui colors and style variables.
 *        Stored inert in ThemeManager and pushed onto ImGui's stack when copied out.
 */
class ScopedStyle
{
public:
	using VarValue = std::variant<float, ImVec2>;

	ScopedStyle() = default;
	~ScopedStyle();

	ScopedStyle(const ScopedStyle& other);
	ScopedStyle& operator=(const ScopedStyle&) = delete;
	ScopedStyle(ScopedStyle&& other) noexcept;
	ScopedStyle& operator=(ScopedStyle&&) = delete;

	void AddColor(ImGuiCol index, const ImVec4& color);
	void AddVar(ImGuiStyleVar index, VarValue value);
	[[nodiscard]] bool IsEmpty() const noexcept { return m_colors.empty() && m_vars.empty(); }

private:
	std::vector<std::pair<ImGuiCol, ImVec4>> m_colors;
	std::vector<std::pair<ImGuiStyleVar, VarValue>> m_vars;
	int m_pushedColors{ 0 };
	int m_pushedVars{ 0 };
}; // cl ScopedStyle

struct ThemeDefinition
{
	std::string key;
	ThemeMetadata metadata;
	ImGuiStyle global_style{};
	ImVec4 clear_color{ 0.059f, 0.067f, 0.082f, 1.0f };
	std::unordered_map<std::string, ScopedStyle> styles;
}; // st ThemeDefinition

class ThemeManager
{
public:
	ThemeManager() = default;

	void LoadThemes(const std::filesystem::path& themes_dir = "./themes");
	bool LoadTheme(const std::string& theme_key, const std::filesystem::path& theme_path);
	bool SetActiveTheme(const std::string& theme_key);

	void ApplyGlobalStyle() const;
	[[nodiscard]] ImVec4 GetClearColor() const;

	[[nodiscard]] ScopedStyle GetStyle(std::string_view style_key) const;
	[[nodiscard]] ScopedStyle GetStyle(std::initializer_list<std::string_view> fallback_keys) const;

	[[nodiscard]] const std::string& GetActiveThemeKey() const noexcept { return m_activeThemeKey; }
	[[nodiscard]] std::vector<std::string> GetAvailableThemeKeys() const;
	[[nodiscard]] const ThemeMetadata* GetThemeMetadata(const std::string& theme_key) const;

	void Clear();

private:
	[[nodiscard]] const ThemeDefinition* GetActiveTheme() const;

	static ThemeMetadata ParseMetadata(const nlohmann::json& root);
	static ImGuiStyle BuildGlobalStyle(const nlohmann::json& styles_node);
	static void CompileScopedStyles(
		const nlohmann::json& styles_node,
		std::unordered_map<std::string, ScopedStyle>& out_styles
	);
	static std::optional<ImVec4> ParseHexColor(std::string_view hex);

	std::unordered_map<std::string, ThemeDefinition> m_themes;
	std::string m_activeThemeKey;
}; // cl ThemeManager

} // ns tb::ui

#endif