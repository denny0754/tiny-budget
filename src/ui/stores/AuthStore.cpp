#include "ui/stores/AuthStore.hpp"
#include "core/db/repo/AuthRepository.hpp"

#include <memory>
#include <sodium.h>

namespace tb::ui
{

AuthStore::AuthStore(tb::db::DatabaseWorker& db_worker)
	: m_dbWorker(db_worker)
{

}

void AuthStore::SignUp(tb::dto::SignUpCommand data, AuthStore::AuthCallback<AuthStore::SignUpResult> callback)
{
	auto callbackState = std::make_shared<AuthCallback<SignUpResult>>(std::move(callback));
	const bool queued = m_dbWorker.PostSystemTask(
		[this, callbackState, data = std::move(data)](const tb::db::SecuritySession& session) mutable {

			AuthStore::SignUpResult callResult;

			auto authRepo = tb::db::AuthRepository(session.Session());

			callResult = authRepo.SignUp(data);

			this->PostTask(
				[result = std::move(callResult), callbackState]() mutable {
					if (*callbackState)
					{
						(*callbackState)(result);
					}
				}
			);
		},
		tb::db::TaskPriority::Authentication);
	if (!queued)
	{
		PostTask([callbackState]() {
			SignUpResult result{};
			result.error = true;
			result.error_message = "The database task queue is full. Please try again.";
			if (*callbackState)
			{
				(*callbackState)(result);
			}
		});
	}
}

void AuthStore::SignIn(tb::dto::SignInCommand data, AuthStore::AuthCallback<AuthStore::SignInResult> callback)
{
	auto callbackState = std::make_shared<AuthCallback<SignInResult>>(std::move(callback));
	const bool queued = m_dbWorker.PostSystemTask(
		[this, callbackState, data = std::move(data)](const tb::db::SecuritySession& session) mutable {

			AuthStore::SignInResult callResult;

			auto authRepo = tb::db::AuthRepository(session.Session());

			callResult = authRepo.SignIn(data);

			this->PostTask(
				[this, result = std::move(callResult), callbackState]() mutable {
					if (!result.error)
					{
						m_currentIdentity = result.data;
					}
					if (*callbackState)
					{
						(*callbackState)(result);
					}
				}
			);
		},
		tb::db::TaskPriority::Authentication);
	if (!queued)
	{
		PostTask([callbackState]() {
			SignInResult result{};
			result.error = true;
			result.error_message = "The database task queue is full. Please try again.";
			if (*callbackState)
			{
				(*callbackState)(result);
			}
		});
	}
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