#include "ui/ViewManager.hpp"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

namespace tb::ui
{

ViewManager::ViewManager(
	const tb::ui::SystemStore& sys_store, const tb::ui::UserStore& usr_store,
	tb::events::Dispatcher& dispatcher,
	const tb::ui::ViewContext& view_context
)
	: m_systemStore(sys_store)
	, m_userStore(usr_store)
	, m_eventDispatcher(dispatcher)
	, m_shouldClose(false)
{
	if (!glfwInit())
	{
		//TODO: Implement logging and error management
	}

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

	float mainScale = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor());
	m_nativeWindow = glfwCreateWindow(
		(int)(static_cast<float>(view_context.width) * mainScale),
		(int)(static_cast<float>(view_context.height) * mainScale),
		view_context.title.c_str(),
		nullptr,
		nullptr
	);

	if (m_nativeWindow == nullptr)
	{
		//TODO: Implement logging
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
			ViewManager* manager = static_cast<tb::ui::ViewManager*>(glfwGetWindowUserPointer(window));
			manager->Close();
		});
	}
}

bool ViewManager::ShouldClose()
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

}

void ViewManager::Render()
{
	static auto clearColor = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);

	ImGui_ImplOpenGL3_NewFrame();
	ImGui_ImplGlfw_NewFrame();
	ImGui::NewFrame();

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
	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();

	glfwDestroyWindow(m_nativeWindow);
	glfwTerminate();
	m_nativeWindow = nullptr;
}

} // ns tb::ui