const std = @import("std");

const atlas = @import("glyph_atlas.zig");
const glyph = @import("glyph_shape_obj.zig");
const typographer = @import("typographer.zig");
const wl = @import("wayland_client.zig");
const wgpu = @import("wgpu_manager.zig");

fn configureWgpuSurface(
    wayland_client: *wl.WaylandClient,
    wgpu_manager: *wgpu.WgpuManager,
) void {
    if (wayland_client.w == wgpu_manager.configured_w and
        wayland_client.h == wgpu_manager.configured_h)
        return;
    wgpu_manager.configureWgpuSurface(
        wayland_client.w,
        wayland_client.h,
    );
}

fn iterate(
    wayland_client: *wl.WaylandClient,
    wgpu_manager: *wgpu.WgpuManager,
) void {
    wayland_client.processEvents();
    if (wayland_client.frame_callback != null or !wayland_client.running)
        return;
    configureWgpuSurface(wayland_client, wgpu_manager);
    wgpu_manager.iterate();
    wayland_client.requestSurfaceFrame();
}

pub fn main(init: std.process.Init) !void {
    var wayland_client = wl.WaylandClient{};
    try wayland_client.init();
    defer wayland_client.deinit();

    var wgpu_manager = wgpu.WgpuManager{};
    try wgpu_manager.init(
        wayland_client.display,
        wayland_client.surface,
    );
    defer wgpu_manager.deinit();

    var font_manager = typographer.FontManager{};
    try font_manager.init();
    defer font_manager.deinit();

    var glyph_atlas = try atlas.GlyphAtlas.init(init.gpa);
    defer glyph_atlas.deinit();

    var caption_one = try glyph.GlyphShapeObj.init();
    defer caption_one.deinit(init.gpa);
    caption_one.shape_str = "Hello figure kerning Text";

    var caption_two = try glyph.GlyphShapeObj.init();
    defer caption_two.deinit(init.gpa);
    caption_two.shape_str = "The quick brown fox jumps over the lazy dog.";

    var shape_objs: std.DoublyLinkedList = .{};
    shape_objs.append(&caption_one.list_node);
    shape_objs.append(&caption_two.list_node);

    var shape_iter: ?*std.DoublyLinkedList.Node = shape_objs.first;
    while (shape_iter) |shape_node| : ({
        shape_iter = shape_node.next;
    }) {
        const shape_obj: *glyph.GlyphShapeObj =
            @fieldParentPtr("list_node", shape_node);
        try shape_obj.reshapeText(
            init.gpa,
            font_manager.hb_font,
        );
        _ = try glyph_atlas.ensureSatisfies(
            init.gpa,
            &font_manager,
            shape_obj,
        );
    }

    while (wayland_client.running)
        iterate(&wayland_client, &wgpu_manager);
}
