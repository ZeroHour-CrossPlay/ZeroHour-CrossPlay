// Stands in for the game in the test of the start screen, see run.sh.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "../../Core/GeneralsX/Platform/iOS/Source/SetupScreen.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>

int main(int, char **)
{
	const std::string documents = std::string(getenv("HOME")) + "/Documents";
	setvbuf(stderr, nullptr, _IOLBF, 0);
	GeneralsX::Platform::Mobile::runSetupScreen(documents, [&] { return std::filesystem::exists(documents + "/Zero Hour/INIZH.big"); });
	fprintf(stderr, "TEST: the game starts\n");

	// Drawing and events must still work after the screen.
	SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
	if (!SDL_Init(SDL_INIT_VIDEO))
		return 1;
	SDL_Window *window = nullptr;
	SDL_Renderer *renderer = nullptr;
	if (!SDL_CreateWindowAndRenderer("test", 0, 0, SDL_WINDOW_FULLSCREEN, &window, &renderer))
		return 1;
	fprintf(stderr, "TEST: window open\n");
	for (;;)
	{
		SDL_Event event;
		while (SDL_PollEvent(&event)) {}
		SDL_SetRenderDrawColor(renderer, 0, 120, 40, 255);
		SDL_RenderClear(renderer);
		SDL_RenderPresent(renderer);
		SDL_Delay(30);
	}
}
