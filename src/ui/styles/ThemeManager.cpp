#include "ui/styles/ThemeManager.hpp"
#include "utils/Logger.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <fstream>
#include <system_error>

#include <nlohmann/json.hpp>

namespace
{

std::optional<ImVec2> ParseVec2(const nlohmann::json& node)
{
	if (!node.is_array() || node.size() != 2 || !node[0].is_number() || !node[1].is_number())
	{
		return std::nullopt;
	}
	return ImVec2(node[0].get<float>(), node[1].get<float>());
}

std::optional<std::string_view> GetString(const nlohmann::json& obj, std::string_view key)
{
	if (!obj.is_object())
	{
		return std::nullopt;
	}
	const auto it = obj.find(key);
	if (it != obj.end() && it->is_string())
	{
		return it->get_ref<const std::string&>();
	}
	return std::nullopt;
}

} // ns

namespace tb::ui
{

// ---------------------------------------------------------------------------
// ScopedStyle
// ---------------------------------------------------------------------------

ScopedStyle::ScopedStyle(const ScopedStyle& other)
	: m_colors(other.m_colors)
	, m_vars(other.m_vars)
{
	for (const auto& [col, value] : m_colors)
	{
		ImGui::PushStyleColor(col, value);
	}
	m_pushedColors = static_cast<int>(m_colors.size());

	for (const auto& [var, value] : m_vars)
	{
		std::visit([var](const auto& v) { ImGui::PushStyleVar(var, v); }, value);
	}
	m_pushedVars = static_cast<int>(m_vars.size());
}

ScopedStyle::ScopedStyle(ScopedStyle&& other) noexcept
	: m_colors(std::move(other.m_colors))
	, m_vars(std::move(other.m_vars))
	, m_pushedColors(std::exchange(other.m_pushedColors, 0))
	, m_pushedVars(std::exchange(other.m_pushedVars, 0))
{
}

ScopedStyle::~ScopedStyle()
{
	if (m_pushedVars > 0)
	{
		ImGui::PopStyleVar(m_pushedVars);
	}
	if (m_pushedColors > 0)
	{
		ImGui::PopStyleColor(m_pushedColors);
	}
}

void ScopedStyle::AddColor(ImGuiCol index, const ImVec4& color)
{
	m_colors.emplace_back(index, color);
}

void ScopedStyle::AddVar(ImGuiStyleVar index, VarValue value)
{
	m_vars.emplace_back(index, value);
}

// ---------------------------------------------------------------------------
// ThemeManager
// ---------------------------------------------------------------------------

void ThemeManager::LoadThemes(const std::filesystem::path& themes_dir)
{
	std::error_code ec;
	if (!std::filesystem::is_directory(themes_dir, ec))
	{
		TB_LOG_CORE_WRN("ThemeManager::LoadThemes: Directory '{}' does not exist.", themes_dir.string());
		return;
	}

	std::vector<std::filesystem::path> files;
	for (const auto& entry : std::filesystem::directory_iterator(themes_dir, ec))
	{
		if (entry.is_regular_file(ec) && entry.path().extension() == ".json")
		{
			files.push_back(entry.path());
		}
	}

	std::sort(files.begin(), files.end());
	for (const auto& path : files)
	{
		LoadTheme(path.stem().string(), path);
	}

	if (m_activeThemeKey.empty() && !m_themes.empty())
	{
		if (m_themes.contains("dark_theme"))
		{
			SetActiveTheme("dark_theme");
		}
		else if (m_themes.contains("default"))
		{
			SetActiveTheme("default");
		}
		else
		{
			SetActiveTheme(m_themes.begin()->first);
		}
	}
}

bool ThemeManager::LoadTheme(const std::string& theme_key, const std::filesystem::path& theme_path)
{
	std::ifstream file(theme_path);
	if (!file.is_open())
	{
		TB_LOG_CORE_WRN("ThemeManager::LoadTheme: Could not open '{}'.", theme_path.string());
		return false;
	}

	nlohmann::json root;
	try
	{
		file >> root;
	}
	catch (const nlohmann::json::parse_error& e)
	{
		TB_LOG_CORE_ERR("ThemeManager::LoadTheme: JSON parse error in '{}': {}", theme_path.string(), e.what());
		return false;
	}

	if (!root.is_object())
	{
		return false;
	}

	const nlohmann::json& stylesNode = (root.contains("styles") && root["styles"].is_object()) ? root["styles"] : root;

	ThemeDefinition def;
	def.key = theme_key;
	def.metadata = ParseMetadata(root);
	def.global_style = BuildGlobalStyle(stylesNode);
	CompileScopedStyles(stylesNode, def.styles);

	if (stylesNode.contains("backgrounds"))
	{
		if (auto appHex = GetString(stylesNode["backgrounds"], "app"))
		{
			if (auto parsed = ParseHexColor(*appHex))
			{
				def.clear_color = *parsed;
			}
		}
	}

	m_themes[theme_key] = std::move(def);
	TB_LOG_CORE_INF("ThemeManager::LoadTheme: Loaded '{}' ({} scoped styles).", theme_key, m_themes[theme_key].styles.size());

	if (m_activeThemeKey == theme_key)
	{
		ApplyGlobalStyle();
	}

	return true;
}

bool ThemeManager::SetActiveTheme(const std::string& theme_key)
{
	if (!m_themes.contains(theme_key))
	{
		TB_LOG_CORE_WRN("ThemeManager::SetActiveTheme: Unknown theme '{}'.", theme_key);
		return false;
	}

	m_activeThemeKey = theme_key;
	ApplyGlobalStyle();
	return true;
}

void ThemeManager::ApplyGlobalStyle() const
{
	if (const auto* theme = GetActiveTheme(); theme != nullptr && ImGui::GetCurrentContext() != nullptr)
	{
		ImGui::GetStyle() = theme->global_style;
	}
}

ImVec4 ThemeManager::GetClearColor() const
{
	if (const auto* theme = GetActiveTheme())
	{
		return theme->clear_color;
	}
	return ImVec4(0.059f, 0.067f, 0.082f, 1.0f);
}

ScopedStyle ThemeManager::GetStyle(std::string_view style_key) const
{
	return GetStyle({ style_key });
}

ScopedStyle ThemeManager::GetStyle(std::initializer_list<std::string_view> fallback_keys) const
{
	const auto* theme = GetActiveTheme();
	if (theme == nullptr)
	{
		return ScopedStyle{};
	}

	for (std::string_view key : fallback_keys)
	{
		if (const auto it = theme->styles.find(std::string(key)); it != theme->styles.end())
		{
			return it->second;
		}
	}
	return ScopedStyle{};
}

std::vector<std::string> ThemeManager::GetAvailableThemeKeys() const
{
	std::vector<std::string> keys;
	keys.reserve(m_themes.size());
	for (const auto& [key, _] : m_themes)
	{
		keys.push_back(key);
	}
	std::sort(keys.begin(), keys.end());
	return keys;
}

const ThemeMetadata* ThemeManager::GetThemeMetadata(const std::string& theme_key) const
{
	const auto it = m_themes.find(theme_key);
	return (it != m_themes.end()) ? &it->second.metadata : nullptr;
}

void ThemeManager::Clear()
{
	m_themes.clear();
	m_activeThemeKey.clear();
}

const ThemeDefinition* ThemeManager::GetActiveTheme() const
{
	if (m_activeThemeKey.empty())
	{
		return nullptr;
	}
	const auto it = m_themes.find(m_activeThemeKey);
	return (it != m_themes.end()) ? &it->second : nullptr;
}

ThemeMetadata ThemeManager::ParseMetadata(const nlohmann::json& root)
{
	ThemeMetadata meta;
	if (!root.contains("metadata") || !root["metadata"].is_object())
	{
		return meta;
	}

	const auto& m = root["metadata"];
	meta.name = std::string(GetString(m, "name").value_or(""));
	meta.description = std::string(GetString(m, "description").value_or(""));

	if (m.contains("author") && m["author"].is_object())
	{
		const auto& a = m["author"];
		const auto first = GetString(a, "firstName").value_or("");
		const auto last = GetString(a, "lastName").value_or("");
		meta.author = (!first.empty() && !last.empty()) ? (std::string(first) + " " + std::string(last)) : std::string(first);
	}
	else
	{
		meta.author = std::string(GetString(m, "author").value_or(""));
	}

	return meta;
}

ImGuiStyle ThemeManager::BuildGlobalStyle(const nlohmann::json& styles_node)
{
	ImGuiStyle style;
	ImGui::StyleColorsDark(&style);

	style.WindowMenuButtonPosition = ImGuiDir_None;
	style.ColorButtonPosition = ImGuiDir_Right;
	style.SeparatorTextBorderSize = 1.0f;
	style.SeparatorTextPadding = ImVec2(12.0f, 4.0f);
	style.DisplaySafeAreaPadding = ImVec2(4.0f, 4.0f);

	if (styles_node.contains("metrics") && styles_node["metrics"].is_object())
	{
		const auto& m = styles_node["metrics"];

		static constexpr std::array<std::pair<std::string_view, ImVec2 ImGuiStyle::*>, 6> kVec2Metrics = { {
			{ "windowPadding", &ImGuiStyle::WindowPadding },
			{ "framePadding", &ImGuiStyle::FramePadding },
			{ "cellPadding", &ImGuiStyle::CellPadding },
			{ "itemSpacing", &ImGuiStyle::ItemSpacing },
			{ "itemInnerSpacing", &ImGuiStyle::ItemInnerSpacing },
			{ "windowTitleAlign", &ImGuiStyle::WindowTitleAlign },
		} };

		static constexpr std::array<std::pair<std::string_view, float ImGuiStyle::*>, 15> kFloatMetrics = { {
			{ "indentSpacing", &ImGuiStyle::IndentSpacing },
			{ "windowRounding", &ImGuiStyle::WindowRounding },
			{ "childRounding", &ImGuiStyle::ChildRounding },
			{ "frameRounding", &ImGuiStyle::FrameRounding },
			{ "popupRounding", &ImGuiStyle::PopupRounding },
			{ "scrollbarRounding", &ImGuiStyle::ScrollbarRounding },
			{ "grabRounding", &ImGuiStyle::GrabRounding },
			{ "tabRounding", &ImGuiStyle::TabRounding },
			{ "windowBorderSize", &ImGuiStyle::WindowBorderSize },
			{ "childBorderSize", &ImGuiStyle::ChildBorderSize },
			{ "popupBorderSize", &ImGuiStyle::PopupBorderSize },
			{ "frameBorderSize", &ImGuiStyle::FrameBorderSize },
			{ "tabBorderSize", &ImGuiStyle::TabBorderSize },
			{ "scrollbarSize", &ImGuiStyle::ScrollbarSize },
			{ "grabMinSize", &ImGuiStyle::GrabMinSize },
		} };

		for (const auto& [key, member] : kVec2Metrics)
		{
			if (const auto it = m.find(key); it != m.end())
			{
				if (auto val = ParseVec2(*it)) style.*member = *val;
			}
		}

		for (const auto& [key, member] : kFloatMetrics)
		{
			if (const auto it = m.find(key); it != m.end() && it->is_number())
			{
				style.*member = it->get<float>();
			}
		}
	}

	struct ColorBinding
	{
		std::string_view section;
		std::string_view key;
		ImGuiCol target;
	};

	static constexpr auto kBindings = std::to_array<ColorBinding>({
			{ "colors", "primary", ImGuiCol_CheckMark },
			{ "colors", "primary", ImGuiCol_SliderGrab },
			{ "colors", "primaryActive", ImGuiCol_SliderGrabActive },
			{ "colors", "primaryHover", ImGuiCol_SeparatorHovered },
			{ "colors", "primaryActive", ImGuiCol_SeparatorActive },
			{ "colors", "primaryHover", ImGuiCol_ResizeGripHovered },
			{ "colors", "primaryActive", ImGuiCol_ResizeGripActive },
			{ "colors", "primary", ImGuiCol_NavCursor },
			{ "colors", "primary", ImGuiCol_TabSelectedOverline },
			{ "colors", "primary", ImGuiCol_DragDropTarget },
			{ "colors", "primary", ImGuiCol_PlotLines },
			{ "colors", "primaryHover", ImGuiCol_PlotLinesHovered },
			{ "colors", "primary", ImGuiCol_PlotHistogram },
			{ "colors", "primaryHover", ImGuiCol_PlotHistogramHovered },
			{ "colors", "selection", ImGuiCol_TextSelectedBg },
			{ "backgrounds", "window", ImGuiCol_WindowBg },
			{ "backgrounds", "child", ImGuiCol_ChildBg },
			{ "backgrounds", "popup", ImGuiCol_PopupBg },
			{ "backgrounds", "titleBar", ImGuiCol_TitleBg },
			{ "backgrounds", "titleBar", ImGuiCol_TitleBgCollapsed },
			{ "backgrounds", "titleBarActive", ImGuiCol_TitleBgActive },
			{ "backgrounds", "menuBar", ImGuiCol_MenuBarBg },
			{ "backgrounds", "header", ImGuiCol_Header },
			{ "backgrounds", "headerHovered", ImGuiCol_HeaderHovered },
			{ "backgrounds", "headerActive", ImGuiCol_HeaderActive },
			{ "backgrounds", "tableHeader", ImGuiCol_TableHeaderBg },
			{ "backgrounds", "tableRow", ImGuiCol_TableRowBg },
			{ "backgrounds", "tableRowAlt", ImGuiCol_TableRowBgAlt },
			{ "backgrounds", "tab", ImGuiCol_Tab },
			{ "backgrounds", "tabHovered", ImGuiCol_TabHovered },
			{ "backgrounds", "tabActive", ImGuiCol_TabSelected },
			{ "backgrounds", "tabUnfocused", ImGuiCol_TabDimmed },
			{ "backgrounds", "tabActive", ImGuiCol_TabDimmedSelected },
			{ "backgrounds", "modalDim", ImGuiCol_ModalWindowDimBg },
			{ "inputs", "bg", ImGuiCol_FrameBg },
			{ "inputs", "hovered", ImGuiCol_FrameBgHovered },
			{ "inputs", "active", ImGuiCol_FrameBgActive },
			{ "borders", "default", ImGuiCol_Border },
			{ "borders", "default", ImGuiCol_Separator },
			{ "borders", "subtle", ImGuiCol_TableBorderLight },
			{ "borders", "strong", ImGuiCol_TableBorderStrong },
			{ "borders", "shadow", ImGuiCol_BorderShadow },
			{ "scrollbars", "bg", ImGuiCol_ScrollbarBg },
			{ "scrollbars", "grab", ImGuiCol_ScrollbarGrab },
			{ "scrollbars", "grabHovered", ImGuiCol_ScrollbarGrabHovered },
			{ "scrollbars", "grabActive", ImGuiCol_ScrollbarGrabActive },
			{ "text", "enabled", ImGuiCol_Text },
			{ "text", "disabled", ImGuiCol_TextDisabled },
			{ "text", "link", ImGuiCol_TextLink },
		});

	for (const auto& [section, key, target] : kBindings)
	{
		if (const auto secIt = styles_node.find(section); secIt != styles_node.end())
		{
			if (auto hex = GetString(*secIt, key))
			{
				if (auto parsed = ParseHexColor(*hex)) style.Colors[target] = *parsed;
			}
		}
	}

	if (const auto btnsIt = styles_node.find("buttons"); btnsIt != styles_node.end() && btnsIt->is_object())
	{
		if (const auto defIt = btnsIt->find("default"); defIt != btnsIt->end() && defIt->is_object())
		{
			for (const auto& [k, col] : {
				std::pair{ "bg", ImGuiCol_Button },
				std::pair{ "hovered", ImGuiCol_ButtonHovered },
				std::pair{ "active", ImGuiCol_ButtonActive } })
			{
				if (auto hex = GetString(*defIt, k))
				{
					if (auto parsed = ParseHexColor(*hex)) style.Colors[col] = *parsed;
				}
			}
		}
	}

	return style;
}

void ThemeManager::CompileScopedStyles(
	const nlohmann::json& styles_node,
	std::unordered_map<std::string, ScopedStyle>& out_styles)
{
	auto addColor = [](ScopedStyle& rule, const nlohmann::json& obj, std::string_view key, ImGuiCol col) {
		if (auto hex = GetString(obj, key))
		{
			if (auto parsed = ParseHexColor(*hex)) rule.AddColor(col, *parsed);
		}
		};

	// 1. Text & semantic color tokens ("colors.<name>", "text.<name>")
	for (std::string_view section : { "colors", "text" })
	{
		if (const auto it = styles_node.find(section); it != styles_node.end() && it->is_object())
		{
			for (const auto& [k, v] : it->items())
			{
				if (v.is_string())
				{
					if (auto col = ParseHexColor(v.get_ref<const std::string&>()))
					{
						ScopedStyle s;
						s.AddColor(ImGuiCol_Text, *col);
						out_styles.emplace(std::string(section) + "." + k, std::move(s));
					}
				}
			}
		}
	}

	// 2. Surface backgrounds ("backgrounds.<name>")
	std::optional<ImVec4> defaultBorder;
	if (const auto bIt = styles_node.find("borders"); bIt != styles_node.end())
	{
		if (auto hex = GetString(*bIt, "default")) defaultBorder = ParseHexColor(*hex);
	}

	if (const auto bgIt = styles_node.find("backgrounds"); bgIt != styles_node.end() && bgIt->is_object())
	{
		for (const auto& [k, v] : bgIt->items())
		{
			if (v.is_string())
			{
				if (auto col = ParseHexColor(v.get_ref<const std::string&>()))
				{
					ScopedStyle s;
					s.AddColor(ImGuiCol_WindowBg, *col);
					s.AddColor(ImGuiCol_ChildBg, *col);
					if (k == "popup") s.AddColor(ImGuiCol_PopupBg, *col);
					if (defaultBorder) s.AddColor(ImGuiCol_Border, *defaultBorder);
					out_styles.emplace("backgrounds." + k, std::move(s));
				}
			}
		}
	}

	// 3. Inputs ("inputs.default", "inputs.disabled")
	if (const auto inIt = styles_node.find("inputs"); inIt != styles_node.end() && inIt->is_object())
	{
		ScopedStyle activeInput;
		addColor(activeInput, *inIt, "bg", ImGuiCol_FrameBg);
		addColor(activeInput, *inIt, "hovered", ImGuiCol_FrameBgHovered);
		addColor(activeInput, *inIt, "active", ImGuiCol_FrameBgActive);
		addColor(activeInput, *inIt, "border", ImGuiCol_Border);
		if (!activeInput.IsEmpty()) out_styles.emplace("inputs.default", std::move(activeInput));

		if (auto hex = GetString(*inIt, "disabled"))
		{
			if (auto col = ParseHexColor(*hex))
			{
				ScopedStyle disabledInput;
				disabledInput.AddColor(ImGuiCol_FrameBg, *col);
				disabledInput.AddColor(ImGuiCol_FrameBgHovered, *col);
				disabledInput.AddColor(ImGuiCol_FrameBgActive, *col);
				out_styles.emplace("inputs.disabled", std::move(disabledInput));
			}
		}
	}

	// 4. Button variants ("buttons.<variant>", "buttons.<variant>.disabled")
	if (const auto btnsIt = styles_node.find("buttons"); btnsIt != styles_node.end() && btnsIt->is_object())
	{
		for (const auto& [variant, btn] : btnsIt->items())
		{
			if (!btn.is_object()) continue;

			ScopedStyle normal;
			addColor(normal, btn, "bg", ImGuiCol_Button);
			addColor(normal, btn, "hovered", ImGuiCol_ButtonHovered);
			addColor(normal, btn, "active", ImGuiCol_ButtonActive);
			addColor(normal, btn, "fg", ImGuiCol_Text);
			addColor(normal, btn, "border", ImGuiCol_Border);
			if (const auto rIt = btn.find("rounding"); rIt != btn.end() && rIt->is_number())
			{
				normal.AddVar(ImGuiStyleVar_FrameRounding, rIt->get<float>());
			}
			if (!normal.IsEmpty()) out_styles.emplace("buttons." + variant, std::move(normal));

			ScopedStyle disabled;
			if (auto hex = GetString(btn, "disabled"))
			{
				if (auto col = ParseHexColor(*hex))
				{
					disabled.AddColor(ImGuiCol_Button, *col);
					disabled.AddColor(ImGuiCol_ButtonHovered, *col);
					disabled.AddColor(ImGuiCol_ButtonActive, *col);
				}
			}
			addColor(disabled, btn, "fgDisabled", ImGuiCol_Text);
			if (!disabled.IsEmpty()) out_styles.emplace("buttons." + variant + ".disabled", std::move(disabled));
		}
	}
}

std::optional<ImVec4> ThemeManager::ParseHexColor(std::string_view hex)
{
	if (!hex.empty() && hex.front() == '#')
	{
		hex.remove_prefix(1);
	}
	if (hex.size() != 6 && hex.size() != 8)
	{
		return std::nullopt;
	}

	std::uint32_t rgba = 0;
	const auto [ptr, ec] = std::from_chars(hex.data(), hex.data() + hex.size(), rgba, 16);
	if (ec != std::errc{} || ptr != hex.data() + hex.size())
	{
		return std::nullopt;
	}

	if (hex.size() == 6)
	{
		rgba = (rgba << 8) | 0xFFu;
	}

	return ImVec4(
		static_cast<float>((rgba >> 24) & 0xFFu) / 255.0f,
		static_cast<float>((rgba >> 16) & 0xFFu) / 255.0f,
		static_cast<float>((rgba >> 8) & 0xFFu) / 255.0f,
		static_cast<float>(rgba & 0xFFu) / 255.0f
	);
}

} // ns tb::ui