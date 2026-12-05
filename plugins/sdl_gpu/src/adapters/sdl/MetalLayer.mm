// KeepComposited on Apple platforms (MetalLayer.hpp). The NSWindow and the tag of its Metal views are SDL's public
// window properties (SDL_video.h: SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, SDL_PROP_WINDOW_COCOA_METAL_VIEW_TAG_NUMBER);
// the view and its layer are AppKit's and Core Animation's. Godot sets the same property in its Metal driver
// (drivers/metal/rendering_context_driver_metal.cpp:161).
#include "MetalLayer.hpp"

#include <SDL3/SDL.h>

#import <AppKit/AppKit.h>
#import <QuartzCore/CAMetalLayer.h>

namespace GYO::Plugins::SDLGPU {

WindowCompositing KeepComposited(SDL_Window* window) {
    const SDL_PropertiesID properties = SDL_GetWindowProperties(window);
    NSWindow* nsWindow = (__bridge NSWindow*)SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
    if (nsWindow == nil) return WindowCompositing::LayerNotFound;
    const Sint64 tag = SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_COCOA_METAL_VIEW_TAG_NUMBER, 0);
    if (tag == 0) return WindowCompositing::LayerNotFound;
    NSView* view = [nsWindow.contentView viewWithTag:static_cast<NSInteger>(tag)];
    if (view == nil || ![view.layer isKindOfClass:[CAMetalLayer class]]) return WindowCompositing::LayerNotFound;
    view.layer.opaque = NO;
    return WindowCompositing::Kept;
}

} // namespace GYO::Plugins::SDLGPU
