#include "ui/stores/AuthStore.hpp"
#include "core/db/repo/AuthRepository.hpp"

#include <sodium.h>

namespace tb::ui
{

AuthStore::AuthStore(tb::db::DatabaseWorker& db_worker)
	: m_dbWorker(db_worker)
{

}

void AuthStore::SignUp(tb::dto::SignUpCommand data, AuthStore::AuthCallback<AuthStore::SignUpResult> callback)
{
	m_dbWorker.PostSystemTask(
		[this, callback = std::move(callback), data = std::move(data)](const tb::db::SecuritySession& session) mutable {

			AuthStore::SignInResult callResult;

			auto authRepo = tb::db::AuthRepository(session.Session());

			callResult = authRepo.SignUp(data);

			this->PostTask(
				[result = std::move(callResult), callback = std::move(callback)]() mutable {
					callback(result);
				}
			);
		}
	);
}

void AuthStore::SignIn(tb::dto::SignInCommand data, AuthStore::AuthCallback<AuthStore::SignInResult> callback)
{
	m_dbWorker.PostSystemTask(
		[this, callback = std::move(callback), data = std::move(data)](const tb::db::SecuritySession& session) mutable {

			AuthStore::SignInResult callResult;

			auto authRepo = tb::db::AuthRepository(session.Session());

			callResult = authRepo.SignIn(data);

			this->PostTask(
				[this, result = std::move(callResult), callback = std::move(callback)]() mutable {
					if (!result.error)
					{
						m_currentIdentity = result.data;
					}
					callback(result);
				}
			);
		}
	);
}

[[nodiscard]] const tb::dto::Identity& AuthStore::GetCurrentIdentity() const noexcept
{
	return m_currentIdentity;
}

void AuthStore::ResetStore()
{
	m_currentIdentity = {};
}

} // ns tb::ui