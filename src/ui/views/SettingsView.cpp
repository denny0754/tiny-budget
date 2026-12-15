#include "ui/stores/AuthStore.hpp"
#include "ui/views/SettingsView.hpp"

#include <cfloat>
#include <format>
#include <string>
#include <string_view>
#include <utility>

#include <imgui.h>

namespace
{

constexpr std::string_view kAppVersion = "1.0.0";
constexpr std::string_view kGithubUrl = "https://github.com/denny0754/tiny-budget";

std::string FormatLanguageLabel(std::string_view code)
{
	if (code == "en")
	{
		return "English (en)";
	}
	if (code == "it")
	{
		return "Italiano (it)";
	}
	if (code == "es")
	{
		return "Espanol (es)";
	}
	if (code == "fr")
	{
		return "Francais (fr)";
	}
	return std::string(code);
}

} // ns

namespace tb::ui
{

SettingsView::SettingsView(
	std::unique_ptr<tb::ui::ViewContext> context,
	std::unique_ptr<tb::ui::ViewData> data
)
	: GenericView(std::move(context), std::move(data))
{
}

void SettingsView::Update()
{
	// Cache available locales once so Render() does not scan the locales directory every frame.
	if (!m_languagesLoaded && GetContext())
	{
		m_availableLanguages = GetContext()->i18n.GetAvailableLanguages();
		m_languagesLoaded = true;
	}
}

tb::ui::LayerType SettingsView::GetLayerType()
{
	return tb::ui::LayerType::User;
}

void SettingsView::Render()
{
	const std::string visibleTitle = Tr("settings.window.title", "Settings");
	const std::string windowTitle = std::format("{}###SettingsView_{}", visibleTitle, GetViewGuid());

	ImGui::SetNextWindowSize(ImVec2(560.0f, 400.0f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(ImVec2(440.0f, 300.0f), ImVec2(FLT_MAX, FLT_MAX));

	bool open = !ShouldClose();
	if (ImGui::Begin(windowTitle.c_str(), &open))
	{
		const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;

		if (ImGui::BeginChild("##SettingsContentRegion", ImVec2(0.0f, -footerHeight)))
		{
			if (ImGui::BeginTabBar("##SettingsTabs"))
			{
				if (ImGui::BeginTabItem(Tr("settings.tab.general", "General").c_str()))
				{
					RenderGeneralTab();
					ImGui::EndTabItem();
				}

				if (ImGui::BeginTabItem(Tr("settings.tab.about", "About").c_str()))
				{
					RenderAboutTab();
					ImGui::EndTabItem();
				}

				ImGui::EndTabBar();
			}
		}
		ImGui::EndChild();

		ImGui::Separator();
		ImGui::Spacing();
		if (ImGui::Button(std::format("{}##close_settings", Tr("common.close", "Close")).c_str(), ImVec2(100.0f, 0.0f)))
		{
			Close();
		}
	}
	ImGui::End();

	if (!open)
	{
		Close();
	}
}

void SettingsView::RenderGeneralTab()
{
	const auto& theme = GetContext()->themeManager;
	auto& i18n = GetContext()->i18n;

	ImGui::Spacing();
	ImGui::TextDisabled("%s", Tr("settings.general.language_section", "Language").c_str());
	ImGui::Separator();
	ImGui::Spacing();

	const ImGuiTableFlags tableFlags =
		ImGuiTableFlags_BordersInnerH |
		ImGuiTableFlags_PadOuterX |
		ImGuiTableFlags_SizingFixedFit;

	if (ImGui::BeginTable("##SettingsLanguageTable", 2, tableFlags))
	{
		ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, 140.0f);
		ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);

		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(Tr("settings.field.language", "Language").c_str());

		ImGui::TableSetColumnIndex(1);
		ImGui::SetNextItemWidth(240.0f);
		const std::string& currentLang = i18n.GetCurrentLanguage();
		const std::string previewLabel = FormatLanguageLabel(currentLang);

		if (ImGui::BeginCombo("##settings_language_combo", previewLabel.c_str()))
		{
			for (const auto& lang : m_availableLanguages)
			{
				const bool isSelected = (lang == currentLang);
				const std::string itemLabel = std::format("{}##{}", FormatLanguageLabel(lang), lang);
				if (ImGui::Selectable(itemLabel.c_str(), isSelected))
				{
					if (lang != currentLang)
					{
						if (i18n.LoadLanguage(lang))
						{
							m_errorMessage.clear();
						}
						else
						{
							m_errorMessage = Tr("settings.error.language_load_failed", "Failed to load selected language.");
						}
					}
				}
				if (isSelected)
				{
					ImGui::SetItemDefaultFocus();
				}
			}
			ImGui::EndCombo();
		}

		ImGui::EndTable();
	}

	if (!m_errorMessage.empty())
	{
		ImGui::Spacing();
		auto style = theme.GetStyle("colors.danger");
		ImGui::TextWrapped("%s", m_errorMessage.c_str());
	}

	ImGui::Spacing();
	ImGui::Spacing();
	ImGui::TextDisabled("%s", Tr("settings.general.user_section", "User Information").c_str());
	ImGui::Separator();
	ImGui::Spacing();

	// AuthStore is registered under SystemStore rather than UserStore.
	const auto& identity = GetContext()->systemStore.GetSubStore<tb::ui::AuthStore>().GetCurrentIdentity();

	if (ImGui::BeginTable("##SettingsUserTable", 2, tableFlags))
	{
		ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, 140.0f);
		ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);

		auto renderRow = [](const std::string& label, const std::string& value) {
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::TextUnformatted(label.c_str());
			ImGui::TableSetColumnIndex(1);
			ImGui::TextWrapped("%s", value.empty() ? "-" : value.c_str());
			};

		renderRow(Tr("auth.fields.first_name", "First Name"), identity.first_name);
		renderRow(Tr("auth.fields.last_name", "Last Name"), identity.last_name);
		renderRow(Tr("auth.fields.email", "Email"), identity.email);
		renderRow(Tr("settings.field.user_id", "User ID"), identity.guid);

		ImGui::EndTable();
	}
}

void SettingsView::RenderAboutTab()
{
	const auto& theme = GetContext()->themeManager;

	ImGui::Spacing();

	const ImGuiTableFlags tableFlags =
		ImGuiTableFlags_BordersInnerH |
		ImGuiTableFlags_PadOuterX |
		ImGuiTableFlags_SizingFixedFit;

	if (ImGui::BeginTable("##SettingsAboutTable", 2, tableFlags))
	{
		ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, 140.0f);
		ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);

		// Application Name
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::TextUnformatted(Tr("settings.about.app_name", "Application").c_str());
		ImGui::TableSetColumnIndex(1);
		ImGui::TextUnformatted(Tr("app.title", "Tiny Budget").c_str());

		// Version
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::TextUnformatted(Tr("settings.about.version", "Version").c_str());
		ImGui::TableSetColumnIndex(1);
		ImGui::TextUnformatted(kAppVersion.data());

		// Description
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::TextUnformatted(Tr("settings.about.description_label", "Description").c_str());
		ImGui::TableSetColumnIndex(1);
		ImGui::TextWrapped(
			"%s",
			Tr(
				"settings.about.description",
				"Cross-platform personal finance and double-entry bookkeeping desktop application."
			).c_str()
		);

		// Links
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(Tr("settings.about.github", "GitHub").c_str());
		ImGui::TableSetColumnIndex(1);
		{
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(kGithubUrl.data());
			ImGui::SameLine();

			const std::string copyLabel = m_copiedGithubUrl
				? Tr("common.copied", "Copied")
				: Tr("common.copy", "Copy");

			if (auto style = theme.GetStyle("buttons.secondary");
				ImGui::SmallButton(std::format("{}##copy_github_url", copyLabel).c_str()))
			{
				ImGui::SetClipboardText(kGithubUrl.data());
				m_copiedGithubUrl = true;
			}
		}

		ImGui::EndTable();
	}
}

std::string SettingsView::Tr(std::string_view key, std::string_view fallback) const
{
	if (GetContext() && GetContext()->i18n.HasKey(key))
	{
		return GetContext()->i18n.GetText(key);
	}
	return std::string(fallback);
}

} // ns tb::ui