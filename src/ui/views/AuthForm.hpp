#ifndef TB_UI_VIEWS_AUTH_FORM_HPP
#define TB_UI_VIEWS_AUTH_FORM_HPP

#include "ui/views/GenericView.hpp"
#include "ui/ViewContext.hpp"
#include "ui/stores/AuthStore.hpp"

#include <array>
#include <string>

namespace tb::ui
{

class AuthForm : public tb::ui::GenericView
{
public:
	AuthForm(
		std::unique_ptr<tb::ui::ViewContext> context,
		std::unique_ptr<tb::ui::ViewData> view_data
	)
		: tb::ui::GenericView(
			std::move(context),
			std::move(view_data)
		)
	{

	}

	void Render() override;

	void Update() override;

	tb::ui::LayerType GetLayerType() override;

private:
	void OnSignIn(const AuthStore::SignInResult& result);

	void OnSignUp(const AuthStore::SignUpResult& result);

	void RefreshLocalizedLabels();

private:
	bool m_isSignUpMode = false;
	std::array<char, 256> m_emailBuffer{};
	std::array<char, 128> m_passwordBuffer{};
	std::array<char, 128> m_confirmPasswordBuffer{};
	std::array<char, 128> m_firstNameBuffer{};
	std::array<char, 128> m_lastNameBuffer{};
	std::string m_errorKey{};
	std::string m_cachedLanguage{};
	std::string m_windowTitle{};
	std::string m_signInTabTitle{};
	std::string m_signUpTabTitle{};
	std::string m_signInSubmitLabel{};
	std::string m_signUpSubmitLabel{};
	bool m_isProcessing{ false };
}; // cl AuthForm

} // ns tb::ui

#endif