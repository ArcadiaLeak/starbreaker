const std = @import("std");

const glyph = @import("glyph_shape_obj.zig");
const typographer = @import("typographer.zig");
const skyline = @import("skyline_packer.zig");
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

    const atlas_w: c_int = 512;
    const atlas_h: c_int = 512;
    const nodes = try init.gpa.alloc(
        skyline.SkylineNode,
        atlas_w,
    );
    defer init.gpa.free(nodes);

    var skyline_packer = skyline.SkylinePacker{};
    try skyline_packer.init(atlas_w, atlas_h, nodes);
    defer skyline_packer.deinit();

    var rects = [_]skyline.SkylineRect{
        .{ .id = 0, .w = 100, .h = 50 },
        .{ .id = 1, .w = 200, .h = 150 },
        .{ .id = 2, .w = 64, .h = 64 },
    };
    _ = try skyline_packer.packRects(&rects);

    const caption_one = try init.gpa.create(glyph.GlyphShapeObj);
    defer init.gpa.destroy(caption_one);

    const caption_two = try init.gpa.create(glyph.GlyphShapeObj);
    defer init.gpa.destroy(caption_two);

    try caption_one.init();
    defer caption_one.deinit(init.gpa);
    caption_one.shape_str = "Hello figure kerning Text";
    try caption_one.reshapeText(init.gpa, font_manager.hb_font.?);

    try caption_two.init();
    defer caption_two.deinit(init.gpa);
    caption_two.shape_str = "The quick brown fox jumps over the lazy dog.";
    try caption_two.reshapeText(init.gpa, font_manager.hb_font.?);

    var shape_objs: std.DoublyLinkedList = .{};
    shape_objs.append(&caption_one.list_node);
    shape_objs.append(&caption_two.list_node);

    // try shape_objs.init();
    // defer shape_objs.deinit();

    while (wayland_client.running)
        iterate(&wayland_client, &wgpu_manager);
}
