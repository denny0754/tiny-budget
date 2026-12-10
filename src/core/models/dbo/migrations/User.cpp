#include "core/models/dbo/migrations/User.hpp"
#include "core/models/dbo/User.hpp"
#include "tb/generated/MigrationSeeds.hpp"
#include "utils/Logger.hpp"

#include <Wt/Dbo/Exception.h>
#include <Wt/Dbo/Session.h>
#include <Wt/Dbo/Transaction.h>
#include <nlohmann/json.hpp>

#include <exception>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace tb::dbo::mgr::user
{
namespace
{

struct LanguageSeed
{
	std::string code;
	std::string english_label;
	std::string native_label;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(LanguageSeed, code, english_label, native_label)

struct AccountTypeSeed
{
	std::string code;
	std::unordered_map<std::string, std::string> labels;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(AccountTypeSeed, code, labels)

struct StatusTextSeed
{
	std::string label;
	std::string description;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(StatusTextSeed, label, description)

struct BookStatusSeed
{
	std::string code;
	bool is_enabled;
	std::unordered_map<std::string, StatusTextSeed> texts;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(BookStatusSeed, code, is_enabled, texts)

struct CurrencySeed
{
	std::string code;
	std::string symbol;
	int decimal_places;
	std::unordered_map<std::string, std::string> labels;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(CurrencySeed, code, symbol, decimal_places, labels)

} // ns anonymous

bool MigrationV1_0(const std::shared_ptr<Wt::Dbo::Session>& session)
{
	bool error = false;

	try
	{
		Wt::Dbo::Transaction trx{ *session };
		session->createTables();

		// 1. Languages
		for (const auto& seed : nlohmann::json::parse(tb::dbo::mgr::seeds::v1_0::kLANGUAGES).get<std::vector<LanguageSeed>>())
		{
			auto lang = std::make_unique<tb::dbo::Language>();
			lang->SetCode(seed.code);
			lang->SetEnglishLabel(seed.english_label);
			lang->SetNativeLabel(seed.native_label);
			session->add(std::move(lang));
		}

		// 2. Account Types
		for (const auto& seed : nlohmann::json::parse(tb::dbo::mgr::seeds::v1_0::kACCOUNT_TYPES).get<std::vector<AccountTypeSeed>>())
		{
			auto accountType = std::make_unique<tb::dbo::AccountType>();
			accountType->SetCode(seed.code);
			auto typePtr = session->add(std::move(accountType));

			for (const auto& [langCode, label] : seed.labels)
			{
				auto text = std::make_unique<tb::dbo::AccountTypeText>();
				text->SetAccountType(typePtr);
				text->SetLanguageIsoCode(langCode);
				text->SetLabel(label);
				session->add(std::move(text));
			}
		}

		// 3. Book Statuses
		for (const auto& seed : nlohmann::json::parse(tb::dbo::mgr::seeds::v1_0::kBOOK_STATUSES).get<std::vector<BookStatusSeed>>())
		{
			auto status = std::make_unique<tb::dbo::BookStatus>();
			status->SetCode(seed.code);
			seed.is_enabled ? status->Enable() : status->Disable();
			auto statusPtr = session->add(std::move(status));

			for (const auto& [langCode, textSeed] : seed.texts)
			{
				auto text = std::make_unique<tb::dbo::BookStatusText>();
				text->SetBookStatus(statusPtr);
				text->SetLanguageIsoCode(langCode);
				text->SetLabel(textSeed.label);
				text->SetDescription(textSeed.description);
				session->add(std::move(text));
			}
		}

		// 4. Currencies
		for (const auto& seed : nlohmann::json::parse(tb::dbo::mgr::seeds::v1_0::kCURRENCIES).get<std::vector<CurrencySeed>>())
		{
			auto currency = std::make_unique<tb::dbo::Currency>();
			currency->SetCode(seed.code);
			currency->SetSymbol(seed.symbol);
			currency->SetDecimalPlaces(seed.decimal_places);
			auto currencyPtr = session->add(std::move(currency));

			for (const auto& [langCode, label] : seed.labels)
			{
				auto text = std::make_unique<tb::dbo::CurrencyText>();
				text->SetCurrency(currencyPtr);
				text->SetLanguageIsoCode(langCode);
				text->SetLabel(label);
				session->add(std::move(text));
			}
		}

		trx.commit();
		TB_LOG_CORE_INF("User Migration v1.0 applied successfully.");
	}
	catch (const Wt::Dbo::Exception& e)
	{
		error = true;
		TB_LOG_CORE_CRT("An error occurred while applying User Migration v1.0: {}", e.what());
	}

	return error;
}

} // ns tb::dbo::mgr::user