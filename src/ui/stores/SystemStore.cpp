#include "ui/stores/SystemStore.hpp"
#include "ui/stores/AuthStore.hpp"

namespace tb::ui
{

SystemStore::SystemStore(tb::db::DatabaseWorker& db_worker)
	:m_dbWorker(db_worker)
{
	RegisterSubStore<tb::ui::AuthStore>(m_dbWorker);
}

void SystemStore::ResetStore()
{
	
}

} // ns tb::ui