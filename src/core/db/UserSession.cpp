#include "UserSession.hpp"

#include "core/models/dbo/User.hpp"
#include "core/models/dbo/migrations/User.hpp"

namespace tb::db
{
void UserSession::MapClasses()
{
	Session()->mapClass<tb::dbo::Book>("book");
	Session()->mapClass<tb::dbo::Account>("account");
	Session()->mapClass<tb::dbo::Partner>("partner");
	Session()->mapClass<tb::dbo::Transaction>("transaction");
	Session()->mapClass<tb::dbo::TransactionItem>("transaction_item");
	Session()->mapClass<tb::dbo::Product>("product");
	Session()->mapClass<tb::dbo::BookStatus>("book_status");
	Session()->mapClass<tb::dbo::BookStatusText>("book_status_text");
	Session()->mapClass<tb::dbo::Currency>("currency");
	Session()->mapClass<tb::dbo::CurrencyText>("currency_text");
	Session()->mapClass<tb::dbo::AccountType>("account_type");
	Session()->mapClass<tb::dbo::AccountTypeText>("account_type_text");
	Session()->mapClass<tb::dbo::Language>("language");
}

int UserSession::ApplyMigrations(int currentVersion)
{
	if (currentVersion == 0 && tb::dbo::mgr::user::MigrationV1_0(Session()))
	{
		return currentVersion;
	}
	if (currentVersion < 2)
	{
		Session()->execute("CREATE INDEX IF NOT EXISTS idx_book_created_on_guid ON book(created_on DESC, guid DESC)");
		Session()->execute("CREATE INDEX IF NOT EXISTS idx_book_guid ON book(guid)");
		Session()->execute("CREATE INDEX IF NOT EXISTS idx_book_name_nocase ON book(name COLLATE NOCASE)");
		Session()->execute("CREATE INDEX IF NOT EXISTS idx_book_description_nocase ON book(description COLLATE NOCASE)");
		Session()->execute("CREATE INDEX IF NOT EXISTS idx_account_book_id ON account(book_id)");
		Session()->execute("CREATE INDEX IF NOT EXISTS idx_partner_book_id ON partner(book_id)");
		Session()->execute("CREATE INDEX IF NOT EXISTS idx_product_book_id ON product(book_id)");
		Session()->execute("CREATE INDEX IF NOT EXISTS idx_transaction_book_id ON \"transaction\"(book_id)");
		Session()->execute("CREATE INDEX IF NOT EXISTS idx_transaction_item_book_id ON transaction_item(book_id)");
	}
	return tb::dbo::LATEST_USER_SCHEMA_VERSION;
}

} // ns tb::db