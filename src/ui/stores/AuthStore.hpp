#ifndef TB_UI_STORES_AUTH_STORE_HPP
#define TB_UI_STORES_AUTH_STORE_HPP

#include "ui/stores/GenericStore.hpp"
#include "core/db/DatabaseWorker.hpp"
#include "core/models/dto/Auth.hpp"
#include "core/models/dto/Identity.hpp"

#include <functional>

namespace tb::ui
{

class AuthStore : public tb::ui::GenericStore
{
public:

	using SignInResult = tb::dto::DataResult<tb::dto::Identity>;
	using SignUpResult = tb::dto::DataResult<tb::dto::Identity>;

	template<typename Result>
	using AuthCallback = std::function<void(const Result&)>;

	explicit AuthStore(tb::db::DatabaseWorker& db_worker);

	void SignUp(tb::dto::SignUpCommand data, AuthStore::AuthCallback<AuthStore::SignUpResult> callback);

	void SignIn(tb::dto::SignInCommand data, AuthStore::AuthCallback<AuthStore::SignInResult> callback);

	[[nodiscard]] const tb::dto::Identity& GetCurrentIdentity() const noexcept;

protected:
	void ResetStore() override;

private:
	tb::db::DatabaseWorker& m_dbWorker;

	tb::dto::Identity m_currentIdentity;
}; // cl SystemStore

} // ns tb::ui

#endif