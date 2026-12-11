#include "core/db/repo/AuthRepository.hpp"
#include "core/models/dbo/Security.hpp"

#include <string>

#include <sodium.h>
#include <Wt/Dbo/Dbo.h>

namespace tb::db
{

AuthRepository::AuthRepository(const std::shared_ptr<Wt::Dbo::Session>& session)
	: tb::db::Repository(session)
{

}

tb::dto::DataResult<tb::dto::Identity> AuthRepository::SignUp(const tb::dto::SignUpCommand& data)
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataResult<tb::dto::Identity> result;

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto identity = std::make_unique<tb::dbo::Identity>();
		auto credential = std::make_unique<tb::dbo::PasswordCredential>();

		identity->SetEmail(data.email);
		identity->SetFirstName(data.first_name);
		identity->SetLastName(data.last_name);
		auto identityPtr = dbSession->add(std::move(identity));

		std::string passwordHash = HashPassword(data.password);
		credential->SetPasswordHash(passwordHash);
		credential->SetIdentity(identityPtr);
		dbSession->add(std::move(credential));

		result.data.email = data.email;
		result.data.first_name = data.first_name;
		result.data.last_name = data.last_name;
		result.data.guid = identityPtr->GetId();
		trx.commit();
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		const std::string details = e.what();
		if (details.find("UNIQUE constraint failed: identity.email") != std::string::npos)
		{
			errorMsg = "An account with this email address already exists.";
		}
		else
		{
			errorMsg = std::format("Error while processing sign-up. Details: {}", details);
		}
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occured during sign-up. Try again later. Details: {}", e.what());
	}

	if (error)
	{
		result.data = {};
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

tb::dto::DataResult<tb::dto::Identity> AuthRepository::SignIn(const tb::dto::SignInCommand& data)
{
	bool error{ false };
	std::string errorMsg{};
	tb::dto::DataResult<tb::dto::Identity> result;

	try
	{
		auto dbSession = Session();
		Wt::Dbo::Transaction trx{ *dbSession };

		auto identities = dbSession->find<tb::dbo::Identity>()
			.where("email = ?")
			.bind(data.email)
			.limit(1)
			.resultList();

		if (!identities.empty())
		{
			auto identity = identities.front();
			auto credentialPtr = identity->GetPasswordCredential();

			if (!credentialPtr)
			{
				error = true;
				errorMsg = "The account credentials are unavailable.";
			}
			else
			{
				const std::string storedHash = credentialPtr->GetPasswordHash();
				if (VerifyPasswordHash(data.password, storedHash))
				{
					result.data.guid = identity->GetId();
					result.data.email = identity->GetEmail();
					result.data.first_name = identity->GetFirstName();
					result.data.last_name = identity->GetLastName();
				}
				else
				{
					error = true;
					errorMsg = "The email or password is invalid.";
				}
			}
		}
		else
		{
			error = true;
			errorMsg = "The email or password is invalid.";
		}
		trx.commit();
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		errorMsg = std::format("Error while processing sign-in. Details: {}", e.what());
	}
	catch (const std::runtime_error& e)
	{
		error = true;
		errorMsg = std::format("An unknown error occured during sign-in. Try again later. Details: {}", e.what());
	}

	if (error)
	{
		result.data = {};
		result.error = error;
		result.error_message = errorMsg;
	}

	return result;
}

std::string AuthRepository::HashPassword(const std::string& password) const
{
	if (static bool initialized = false; !initialized)
	{
		if (sodium_init() < 0)
		{
			throw std::runtime_error("Fatal: Failed to initialize libsodium environment.");
		}
		initialized = true;
	}

	// Buffer required by libsodium for stored password strings
	char hashedPasswordBuf[crypto_pwhash_STRBYTES];

	if (crypto_pwhash_str(
		hashedPasswordBuf,
		password.c_str(),
		password.length(),
		crypto_pwhash_OPSLIMIT_MODERATE,
		crypto_pwhash_MEMLIMIT_MODERATE
	) != 0)
	{
		throw std::runtime_error("Fatal: Out of memory or system error while hashing password.");
	}

	return std::string(hashedPasswordBuf);
}

bool AuthRepository::VerifyPasswordHash(const std::string& password, const std::string& hash) const
{
	if (static bool initialized = false; !initialized)
	{
		if (sodium_init() < 0)
		{
			throw std::runtime_error("Fatal: Failed to initialize libsodium environment.");
		}
		initialized = true;
	}

	if (hash.empty())
	{
		return false;
	}

	return (crypto_pwhash_str_verify(
		hash.c_str(),
		password.c_str(),
		password.length()
	) == 0);
}

} // ns tb::db