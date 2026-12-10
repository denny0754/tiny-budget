#ifndef TB_UI_STORES_USER_STORE_HPP
#define TB_UI_STORES_USER_STORE_HPP

#include "ui/stores/GenericStore.hpp"
#include "core/db/DatabaseWorker.hpp"

namespace tb::ui
{

class UserStore : public tb::ui::GenericStore
{
public:
	explicit UserStore(const tb::db::DatabaseWorker& db_worker);

protected:
	void ResetStore() override;

private:
	const tb::db::DatabaseWorker& m_dbWorker;
}; // cl UserStore

} // ns tb::ui

#endif