#include "ui/stores/AccountStore.hpp"
#include "ui/stores/AccountTypeStore.hpp"
#include "ui/stores/BookStore.hpp"
#include "ui/stores/CurrencyStore.hpp"
#include "ui/stores/PartnerStore.hpp"
#include "ui/stores/ProductStore.hpp"
#include "ui/stores/TransactionStore.hpp"
#include "ui/stores/UserStore.hpp"
#include "utils/Logger.hpp"

namespace tb::ui
{

UserStore::UserStore(tb::db::DatabaseWorker& db_worker)
	: m_dbWorker(db_worker)
{
	auto& bookStore = RegisterSubStore<tb::ui::BookStore>(m_dbWorker);
	RegisterSubStore<tb::ui::CurrencyStore>(m_dbWorker);
	RegisterSubStore<tb::ui::AccountTypeStore>(m_dbWorker);
	RegisterSubStore<tb::ui::AccountStore>(m_dbWorker, bookStore);
	RegisterSubStore<tb::ui::PartnerStore>(m_dbWorker, bookStore);
	RegisterSubStore<tb::ui::ProductStore>(m_dbWorker, bookStore);
	RegisterSubStore<tb::ui::TransactionStore>(m_dbWorker, bookStore);
}

void UserStore::ResetStore()
{
	ClearTasks();
	TB_LOG_CORE_INF("UserStore::ResetStore - Store reset");
}

} // ns tb::ui