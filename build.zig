const std = @import("std");

pub fn build(b: *std.Build) void {
    const target = b.standardTargetOptions(.{});
    const optimize = b.standardOptimizeOption(.{});

    const exe_module = b.createModule(.{
        .root_source_file = b.path("src/main.zig"),
        .target = target,
        .optimize = optimize,
        .link_libc = true,
        .link_libcpp = true,
    });

    exe_module.linkSystemLibrary("freetype", .{});
    exe_module.linkSystemLibrary("icuuc", .{});
    exe_module.linkSystemLibrary("harfbuzz", .{});
    exe_module.linkSystemLibrary("wayland-client", .{});
    exe_module.linkSystemLibrary("webgpu_dawn", .{});

    exe_module.addObjectFile(b.path("build/fractional-scale-v1-protocol.o"));
    exe_module.addObjectFile(b.path("build/viewporter-protocol.o"));
    exe_module.addObjectFile(b.path("build/xdg-decoration-unstable-v1-protocol.o"));
    exe_module.addObjectFile(b.path("build/xdg-shell-protocol.o"));

    const exe = b.addExecutable(.{
        .name = "starbreaker",
        .root_module = exe_module,
    });
    exe.use_llvm = true;
    b.installArtifact(exe);

    const run_step = b.step("run", "Run the app");
    const run_cmd = b.addRunArtifact(exe);
    run_step.dependOn(&run_cmd.step);

    run_cmd.step.dependOn(b.getInstallStep());
    run_cmd.addPassthruArgs();
}
