#include "ui/stores/UserStore.hpp"

namespace tb::ui
{

UserStore::UserStore(const tb::db::DatabaseWorker& db_worker)
	: m_dbWorker(db_worker)
{

}

void UserStore::ResetStore()
{
	
}

} // ns tb::ui