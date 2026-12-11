#include "ui/views/AuthForm.hpp"
#include "events/SignedIn.hpp"
#include "utils/Logger.hpp"

#include <format>
#include <string>

#include <imgui.h>

namespace tb::ui
{

void AuthForm::Render()
{
	auto& i18n = GetContext()->i18n;
	if (m_cachedLanguage != i18n.GetCurrentLanguage())
	{
		RefreshLocalizedLabels();
	}

	ImGuiIO& io = ImGui::GetIO();
	const ImVec2 centerPos{ io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f };
	ImGui::SetNextWindowPos(centerPos, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize({ 440.0f, 0.0f }, ImGuiCond_Always);

	if (!ImGui::Begin(
		m_windowTitle.c_str(),
		nullptr,
		ImGuiWindowFlags_NoSavedSettings |
		ImGuiWindowFlags_NoCollapse |
		ImGuiWindowFlags_NoResize |
		ImGuiWindowFlags_NoMove
	))
	{
		ImGui::End();
		return;
	}

	bool focusFirstField = ImGui::IsWindowAppearing();

	// Top header row: App title on the left, compact language selector on the right
	{
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(i18n.GetText("app.title").c_str());

		constexpr float selectorWidth = 72.0f;
		const float rightAlignX = ImGui::GetWindowContentRegionMax().x - selectorWidth;
		ImGui::SameLine(rightAlignX);
		ImGui::SetNextItemWidth(selectorWidth);

		const std::string& currentLang = i18n.GetCurrentLanguage();
		if (ImGui::BeginCombo("###lang_selector", currentLang.c_str()))
		{
			for (const auto& lang : i18n.AvailableLanguages())
			{
				const bool isSelected = (lang == currentLang);
				if (ImGui::Selectable(lang.c_str(), isSelected) && !isSelected)
				{
					i18n.LoadLanguage(lang);
				}

				if (isSelected)
				{
					ImGui::SetItemDefaultFocus();
				}
			}
			ImGui::EndCombo();
		}
	}

	ImGui::Spacing();

	if (ImGui::BeginTabBar("AUTH_TAB_BAR"))
	{
		// Sign-In Form Tab
		if (ImGui::BeginTabItem(m_signInTabTitle.c_str()))
		{
			if (m_isSignUpMode)
			{
				m_isSignUpMode = false;
				m_errorKey.clear();
				m_passwordBuffer.fill('\0');
				m_confirmPasswordBuffer.fill('\0');
				focusFirstField = true;
			}

			ImGui::BeginDisabled(m_isProcessing);
			ImGui::Dummy({ 0.0f, 4.0f });

			// Email
			ImGui::TextUnformatted(i18n.GetText("auth.fields.email").c_str());
			if (focusFirstField)
			{
				ImGui::SetKeyboardFocusHere();
			}
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputText("###sign_in_email", m_emailBuffer.data(), m_emailBuffer.size());

			ImGui::Spacing();

			// Password
			ImGui::TextUnformatted(i18n.GetText("auth.fields.password").c_str());
			ImGui::SetNextItemWidth(-FLT_MIN);
			bool submitTriggered = ImGui::InputText(
				"###sign_in_password",
				m_passwordBuffer.data(),
				m_passwordBuffer.size(),
				ImGuiInputTextFlags_Password | ImGuiInputTextFlags_EnterReturnsTrue
			);

			ImGui::Dummy({ 0.0f, 6.0f });

			if (ImGui::Button(m_signInSubmitLabel.c_str(), ImVec2(-FLT_MIN, 34.0f)))
			{
				submitTriggered = true;
			}

			if (submitTriggered)
			{
				m_isProcessing = true;
				m_errorKey.clear();

				// TODO: Implement Sign-In logic here
				// - Authenticate m_emailBuffer and m_passwordBuffer against SystemStore
				// - On failure: set m_errorKey = "auth.errors.invalid_credentials"
				// - On success: unlock UserStore database and transition view
				GetContext()->systemStore.GetSubStore<tb::ui::AuthStore>().SignIn(
					tb::dto::SignInCommand(std::string(m_emailBuffer.data()), std::string(m_passwordBuffer.data())),
					std::bind_front(&AuthForm::OnSignIn, this)
				);
			}

			ImGui::EndDisabled();
			ImGui::EndTabItem();
		}

		// Sign-Up Form Tab
		if (ImGui::BeginTabItem(m_signUpTabTitle.c_str()))
		{
			if (!m_isSignUpMode)
			{
				m_isSignUpMode = true;
				m_errorKey.clear();
				m_passwordBuffer.fill('\0');
				m_confirmPasswordBuffer.fill('\0');
				focusFirstField = true;
			}

			ImGui::BeginDisabled(m_isProcessing);
			ImGui::Dummy({ 0.0f, 4.0f });

			// Side-by-side First Name & Last Name
			const float spacing = ImGui::GetStyle().ItemSpacing.x;
			const float halfWidth = (ImGui::GetContentRegionAvail().x - spacing) * 0.5f;

			ImGui::BeginGroup();
			ImGui::TextUnformatted(i18n.GetText("auth.fields.first_name").c_str());
			if (focusFirstField)
			{
				ImGui::SetKeyboardFocusHere();
			}
			ImGui::SetNextItemWidth(halfWidth);
			ImGui::InputText("###first_name", m_firstNameBuffer.data(), m_firstNameBuffer.size());
			ImGui::EndGroup();

			ImGui::SameLine();

			ImGui::BeginGroup();
			ImGui::TextUnformatted(i18n.GetText("auth.fields.last_name").c_str());
			ImGui::SetNextItemWidth(halfWidth);
			ImGui::InputText("###last_name", m_lastNameBuffer.data(), m_lastNameBuffer.size());
			ImGui::EndGroup();

			ImGui::Spacing();

			// Email
			ImGui::TextUnformatted(i18n.GetText("auth.fields.email").c_str());
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputText("###sign_up_email", m_emailBuffer.data(), m_emailBuffer.size());

			ImGui::Spacing();

			// Password
			ImGui::TextUnformatted(i18n.GetText("auth.fields.password").c_str());
			ImGui::SetNextItemWidth(-FLT_MIN);
			bool submitTriggered = ImGui::InputText(
				"###sign_up_password",
				m_passwordBuffer.data(),
				m_passwordBuffer.size(),
				ImGuiInputTextFlags_Password | ImGuiInputTextFlags_EnterReturnsTrue
			);

			ImGui::Spacing();

			// Confirm Password
			ImGui::TextUnformatted(i18n.GetText("auth.fields.confirm_password").c_str());
			ImGui::SetNextItemWidth(-FLT_MIN);
			submitTriggered |= ImGui::InputText(
				"###confirm_password",
				m_confirmPasswordBuffer.data(),
				m_confirmPasswordBuffer.size(),
				ImGuiInputTextFlags_Password | ImGuiInputTextFlags_EnterReturnsTrue
			);

			ImGui::Dummy({ 0.0f, 6.0f });

			if (ImGui::Button(m_signUpSubmitLabel.c_str(), ImVec2(-FLT_MIN, 34.0f)))
			{
				submitTriggered = true;
			}

			if (submitTriggered)
			{
				m_isProcessing = true;
				m_errorKey.clear();

				// TODO: Implement Sign-Up logic here
				// - Validate m_firstNameBuffer, m_lastNameBuffer, m_emailBuffer, m_passwordBuffer
				// - Check m_passwordBuffer == m_confirmPasswordBuffer (set m_errorKey = "auth.errors.passwords_mismatch" on mismatch)
				// - Create user account in SystemStore / UserStore and emit authentication event
				GetContext()->systemStore.GetSubStore<tb::ui::AuthStore>().SignUp(
					{
						std::string(m_firstNameBuffer.data()),
						std::string(m_lastNameBuffer.data()),
						std::string(m_emailBuffer.data()),
						std::string(m_passwordBuffer.data())
					},
					std::bind_front(&AuthForm::OnSignUp, this)
				);
			}

			ImGui::EndDisabled();
			ImGui::EndTabItem();
		}

		ImGui::EndTabBar();
	}

	// Display error feedback banner if any operation failed
	if (!m_errorKey.empty())
	{
		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.3f, 0.3f, 1.0f));
		ImGui::TextWrapped("%s", i18n.GetText(m_errorKey).c_str());
		ImGui::PopStyleColor();
	}

	ImGui::End();
}

void AuthForm::RefreshLocalizedLabels()
{
	auto& i18n = GetContext()->i18n;
	m_cachedLanguage = i18n.GetCurrentLanguage();
	m_windowTitle = std::format("{}###{}", i18n.GetText("auth.title"), GetViewGuid());
	m_signInTabTitle = std::format("{}###sign_in_tab", i18n.GetText("auth.sign_in.title"));
	m_signUpTabTitle = std::format("{}###sign_up_tab", i18n.GetText("auth.sign_up.title"));
	m_signInSubmitLabel = std::format("{}###sign_in_submit", i18n.GetText("auth.sign_in.submit"));
	m_signUpSubmitLabel = std::format("{}###sign_up_submit", i18n.GetText("auth.sign_up.submit"));
}

void AuthForm::Update()
{
	//NOTE: No use for this method yet.
}

tb::ui::LayerType AuthForm::GetLayerType()
{
	return tb::ui::LayerType::Global;
}

void AuthForm::OnSignIn(const AuthStore::SignInResult& result)
{
	if (result.error)
	{
		TB_LOG_CORE_DBG("OnSignIn postsed: {}", result.error_message);
		m_errorKey = result.error_message;
	}
	else
	{
		TB_LOG_CORE_DBG("User signed-in succesfully.");
		GetContext()->eventDispatcher->Push<tb::events::SignedIn>(
			result.data.guid
		);
		Close();
	}		
	m_isProcessing = false;
}

void AuthForm::OnSignUp(const AuthStore::SignUpResult& result)
{
	TB_LOG_CORE_DBG("OnSignUp postsed: {}", result.error_message);
	m_isProcessing = false;
}

} // ns tb::ui