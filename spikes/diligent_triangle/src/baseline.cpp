#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>

#ifdef __EMSCRIPTEN__
#    include <emscripten/emscripten.h>
#endif

namespace {

struct App
{
    SDL_Window*   window     = nullptr;
    SDL_GLContext gl_context = nullptr;
    bool          first_frame = true;
};

void render_frame(void* user_data)
{
    auto& app = *static_cast<App*>(user_data);
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        if (event.type == SDL_EVENT_QUIT)
        {
#ifdef __EMSCRIPTEN__
            emscripten_cancel_main_loop();
#else
            SDL_Log("Quit requested");
#endif
            return;
        }
    }

    glViewport(0, 0, 800, 600);
    glClearColor(0.12f, 0.12f, 0.16f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    SDL_GL_SwapWindow(app.window);

    if (app.first_frame)
    {
        app.first_frame = false;
#ifdef __EMSCRIPTEN__
        EM_ASM({
            console.log('[baseline] first frame ms from module start: ' +
                        (performance.now() - globalThis.spikeStart).toFixed(1));
        });
#endif
    }
}

} // namespace

int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;
    App app;
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_Init: %s", SDL_GetError());
        return 1;
    }
#ifdef __EMSCRIPTEN__
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#endif
    app.window = SDL_CreateWindow("Diligent spike baseline", 800, 600, SDL_WINDOW_OPENGL);
    app.gl_context = SDL_GL_CreateContext(app.window);
    SDL_GL_MakeCurrent(app.window, app.gl_context);

#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop_arg(render_frame, &app, 0, 1);
#else
    for (;;)
    {
        render_frame(&app);
    }
#endif
    return 0;
}
