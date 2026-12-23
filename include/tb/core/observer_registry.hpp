#ifndef TB_CORE_OBSERVER_REGISTRY_HPP
#define TB_CORE_OBSERVER_REGISTRY_HPP

#include <tb/core/message.hpp>
#include <tb/core/module_id.hpp>

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace tb::core
{

using Observer = std::function<void(const tb::core::Message& message)>;

class ObserverRegistry
{
public:
	ObserverRegistry(tb::core::ModuleId module_id);

	~ObserverRegistry();

	bool RegisterObserver(
		const std::string& queue,
		tb::core::Observer observer
	);

	const std::vector<tb::core::Observer>& GetQueueObservers(const std::string& queue);

	bool IsQueueUsed(const std::string& queue);

private:
	std::unordered_map<std::string, std::vector<tb::core::Observer>> m_observers;

	tb::core::ModuleId m_moduleId;

}; // cl ObserverRegistry

} // ns tb

#endif