#include "ui/ViewManager.hpp"
#include "utils/Logger.hpp"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

namespace tb::ui
{

ViewManager::ViewManager(
	tb::ui::SystemStore& sys_store, tb::ui::UserStore& usr_store,
	tb::events::Dispatcher& dispatcher,
	tb::utils::i18n& i18n,
	const tb::ui::WindowContext& window_context
)
	: m_i18n(i18n)
	, m_systemStore(sys_store)
	, m_userStore(usr_store)
	, m_eventDispatcher(dispatcher)
	, m_shouldClose(false)
{
	glfwSetErrorCallback([](int error_code, const char* description) {
		TB_LOG_CORE_CRT("GLFW encountered an error:\nDetails:\n\tError Code: {}\n\tDescription: {}", error_code, description);
		});
	if (!glfwInit())
	{
		TB_LOG_CORE_CRT("GLFW failed to initialize.");
		m_shouldClose = true;
		return;
	}

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

	float mainScale = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor());
	m_nativeWindow = glfwCreateWindow(
		(int)(static_cast<float>(window_context.width) * mainScale),
		(int)(static_cast<float>(window_context.height) * mainScale),
		window_context.title.c_str(),
		nullptr,
		nullptr
	);

	if (m_nativeWindow == nullptr)
	{
		TB_LOG_CORE_CRT("GLFW native windows couldn't be initialized. Check error logs for more details.");
		// We do not allow the UI to start
		m_shouldClose = true;
	}
	else
	{
		glfwMakeContextCurrent(m_nativeWindow);
		glfwSwapInterval(1);

		IMGUI_CHECKVERSION();
		ImGui::CreateContext();
		ImGuiIO& io = ImGui::GetIO();
		// Enable Keyboard Controls
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

		ImGui::StyleColorsDark();
		ImGuiStyle& style = ImGui::GetStyle();
		style.ScaleAllSizes(mainScale);
		style.FontScaleDpi = mainScale;

		ImGui_ImplGlfw_InitForOpenGL(m_nativeWindow, true);
		ImGui_ImplOpenGL3_Init(nullptr);

		glfwSetWindowUserPointer(m_nativeWindow, this);

		glfwSetWindowCloseCallback(m_nativeWindow, [](GLFWwindow* window) {
			auto manager = static_cast<tb::ui::ViewManager*>(glfwGetWindowUserPointer(window));
			manager->Close();
			});

		m_eventDispatcher.RegisterListener<tb::events::PushView>(
			TB_BIND_LISTENER(OnPushView)
		);

		m_themeManager = std::make_unique<tb::ui::ThemeManager>();
		m_themeManager->LoadThemes();

		TB_LOG_CORE_INF("Window context initialized succesfully. Details:\n\tWindow Size: {}x{}\n\tVSYNC: {}", window_context.width, window_context.height, "Yes");
	}
}

bool ViewManager::ShouldClose() const
{
	return m_shouldClose;
}

void ViewManager::Close()
{
	m_shouldClose = true;
}

void ViewManager::PollEvents()
{
	glfwPollEvents();
}

void ViewManager::Update()
{
	std::erase_if(m_globalViews, [](const std::unique_ptr<tb::ui::GenericView>& view) {
		return view->ShouldClose();
		});
	std::erase_if(m_userViews, [](const std::unique_ptr<tb::ui::GenericView>& view) {
		return view->ShouldClose();
		});


	//NOTE: Update methods are not currently being used and are not forseen to be
	//		actually used in the future. This is mostly because logic is already being
	//		applied inside ::Render() methods.
	//		At the current state of the application, ::Update() methods will stay as
	//		empty ones, with hope of having a usage for them. If not, they will be removed.
	for (const auto& view : m_globalViews)
	{
		view->Update();
	}

	for (const auto& view : m_userViews)
	{
		view->Update();
	}
}

void ViewManager::Render()
{
	static auto clearColor = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);

	ImGui_ImplOpenGL3_NewFrame();
	ImGui_ImplGlfw_NewFrame();
	ImGui::NewFrame();

	// Push global theme
	m_themeManager->ApplyGlobalStyle();

	for (const auto& view : m_globalViews)
	{
		view->Render();
	}

	for (const auto& view : m_userViews)
	{
		view->Render();
	}

	//ImGui::ShowMetricsWindow();

	ImGui::Render();
	int displayWidth{ 0 };
	int displayHeight{ 0 };
	glfwGetFramebufferSize(m_nativeWindow, &displayWidth, &displayHeight);
	glViewport(0, 0, displayWidth, displayHeight);
	glClearColor(clearColor.x * clearColor.w, clearColor.y * clearColor.w, clearColor.z * clearColor.w, clearColor.w);
	glClear(GL_COLOR_BUFFER_BIT);
	ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

	glfwSwapBuffers(m_nativeWindow);
}


ViewManager::~ViewManager()
{
	m_userViews.clear();
	m_globalViews.clear();

	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();

	glfwDestroyWindow(m_nativeWindow);
	glfwTerminate();
	m_nativeWindow = nullptr;
}

void ViewManager::OnPushView(const tb::events::PushView& event)
{
	auto scopedDispatcher = m_eventDispatcher.GetScopedDispatcher();
	auto viewContext = std::make_unique<tb::ui::ViewContext>(
		std::move(scopedDispatcher),
		m_systemStore,
		m_userStore,
		m_i18n,
		*m_themeManager
	);

	if (auto view = event.CreateView(std::move(viewContext)); view != nullptr)
	{
		switch (view->GetLayerType())
		{
		case tb::ui::LayerType::Global:
		{
			m_globalViews.emplace_back(std::move(view));
			break;
		}
		case tb::ui::LayerType::User:
		{
			m_userViews.emplace_back(std::move(view));
			break;
		}
		case tb::ui::LayerType::Unknown:
		{
			//TODO: Handle unknown view layer type
			break;
		}
		}
	}
	event.Handled = true;
}

void ViewManager::Reset()
{
	m_userViews.clear();
	m_globalViews.clear();
}

} // ns tb::ui