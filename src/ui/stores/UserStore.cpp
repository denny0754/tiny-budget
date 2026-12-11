#include "ui/stores/UserStore.hpp"
#include "ui/stores/BookStore.hpp"

namespace tb::ui
{

UserStore::UserStore(tb::db::DatabaseWorker& db_worker)
	: m_dbWorker(db_worker)
{
	RegisterSubStore<tb::ui::BookStore>(m_dbWorker);
}

void UserStore::ResetStore()
{
}

} // ns tb::ui