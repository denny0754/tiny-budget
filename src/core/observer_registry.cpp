#include <tb/core/observer_registry.hpp>

#include <tb/core/bus_authorization_sequence.hpp>

namespace tb::core
{

ObserverRegistry::ObserverRegistry(tb::core::ModuleId module_id)
	: m_moduleId(module_id)
{

}

ObserverRegistry::~ObserverRegistry()
{
	m_observers.clear();
}

bool ObserverRegistry::RegisterObserver(
	const std::string& queue,
	tb::core::Observer observer
)
{
	if (tb::core::CheckModuleAuthorization(m_moduleId, queue))
	{
		m_observers[queue].push_back(std::move(observer));
		return true;
	}
	return false;
}

const std::vector<tb::core::Observer>& ObserverRegistry::GetQueueObservers(const std::string& queue)
{
	static const std::vector<tb::core::Observer> kEmptyObserverList{};
	if (m_observers.find(queue) != m_observers.end())
	{
		return m_observers.at(queue);
	}
	return kEmptyObserverList;
}

bool ObserverRegistry::IsQueueUsed(const std::string& queue)
{
	return m_observers.find(queue) != m_observers.end();
}

} // ns tb