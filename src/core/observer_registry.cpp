#include <tb/core/observer_registry.hpp>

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

void ObserverRegistry::RegisterObserver(
	const std::string& queue,
	tb::core::Observer observer
)
{
	m_observers[queue].push_back(std::move(observer));
}

const std::vector<tb::core::Observer>& ObserverRegistry::GetQueueObservers(const std::string& queue)
{
	if (m_observers.find(queue) != m_observers.end())
	{
		return m_observers.at(queue);
	}
	return {};
}

bool ObserverRegistry::IsQueueUsed(const std::string& queue)
{
	return m_observers.find(queue) != m_observers.end();
}

} // ns tb