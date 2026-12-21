.POSIX:

CC = cc
AR = ar
ARFLAGS = rc
RM = rm -f

C89_FLAGS = -std=c89 -pedantic -Wall -Wextra
DEFS = -DDOOM_FAST_TICK \
	-DDOOM_IMPLEMENT_PRINT \
	-DDOOM_IMPLEMENT_MALLOC \
	-DDOOM_IMPLEMENT_FILE_IO \
	-DDOOM_IMPLEMENT_SOCKETS \
	-DDOOM_IMPLEMENT_GETTIME \
	-DDOOM_IMPLEMENT_EXIT \
	-DDOOM_IMPLEMENT_GETENV

CFLAGS = $(C89_FLAGS) -O2 $(DEFS) -Isrc
LDFLAGS =

DOOM_OBJS = \
	src/DOOM/DOOM.o \
	src/DOOM/am_map.o \
	src/DOOM/d_items.o \
	src/DOOM/d_main.o \
	src/DOOM/d_net.o \
	src/DOOM/doomdef.o \
	src/DOOM/doomstat.o \
	src/DOOM/dstrings.o \
	src/DOOM/f_finale.o \
	src/DOOM/f_wipe.o \
	src/DOOM/g_game.o \
	src/DOOM/hu_lib.o \
	src/DOOM/hu_stuff.o \
	src/DOOM/i_net.o \
	src/DOOM/i_sound.o \
	src/DOOM/i_system.o \
	src/DOOM/i_video.o \
	src/DOOM/info.o \
	src/DOOM/m_argv.o \
	src/DOOM/m_bbox.o \
	src/DOOM/m_cheat.o \
	src/DOOM/m_fixed.o \
	src/DOOM/m_menu.o \
	src/DOOM/m_misc.o \
	src/DOOM/m_random.o \
	src/DOOM/m_swap.o \
	src/DOOM/p_ceilng.o \
	src/DOOM/p_doors.o \
	src/DOOM/p_enemy.o \
	src/DOOM/p_floor.o \
	src/DOOM/p_inter.o \
	src/DOOM/p_lights.o \
	src/DOOM/p_map.o \
	src/DOOM/p_maputl.o \
	src/DOOM/p_mobj.o \
	src/DOOM/p_plats.o \
	src/DOOM/p_pspr.o \
	src/DOOM/p_saveg.o \
	src/DOOM/p_setup.o \
	src/DOOM/p_sight.o \
	src/DOOM/p_spec.o \
	src/DOOM/p_switch.o \
	src/DOOM/p_telept.o \
	src/DOOM/p_tick.o \
	src/DOOM/p_user.o \
	src/DOOM/r_bsp.o \
	src/DOOM/r_data.o \
	src/DOOM/r_draw.o \
	src/DOOM/r_main.o \
	src/DOOM/r_plane.o \
	src/DOOM/r_segs.o \
	src/DOOM/r_sky.o \
	src/DOOM/r_things.o \
	src/DOOM/s_sound.o \
	src/DOOM/sounds.o \
	src/DOOM/st_lib.o \
	src/DOOM/st_stuff.o \
	src/DOOM/tables.o \
	src/DOOM/v_video.o \
	src/DOOM/w_wad.o \
	src/DOOM/wi_stuff.o \
	src/DOOM/z_zone.o

OS_OBJS = \
	src/os/doom_libc.o \
	src/os/doom_posix.o

all: libdoom.a pd_tests pd_tests_single pd_vfs_example pd_stability_tests

libdoom.a: $(DOOM_OBJS)
	$(AR) $(ARFLAGS) libdoom.a $(DOOM_OBJS)

.c.o:
	$(CC) $(CFLAGS) -c $< -o $@

pd_tests: examples/Tests/tests.o $(OS_OBJS) libdoom.a
	$(CC) $(CFLAGS) examples/Tests/tests.o $(OS_OBJS) libdoom.a $(LDFLAGS) -o pd_tests

pd_tests_single: examples/Tests/tests.c PureDOOM.h
	$(CC) $(CFLAGS) -DDOOM_EXAMPLE_USE_SINGLE_HEADER examples/Tests/tests.c $(LDFLAGS) -o pd_tests_single

pd_vfs_example: examples/VFS/vfs_example.c libdoom.a
	$(CC) $(C89_FLAGS) -O2 -DDOOM_FAST_TICK -Isrc examples/VFS/vfs_example.c libdoom.a $(LDFLAGS) -o pd_vfs_example

pd_stability_tests: examples/Tests/stability_tests.c libdoom.a
	$(CC) $(C89_FLAGS) -O2 -DDOOM_FAST_TICK -Isrc examples/Tests/stability_tests.c libdoom.a $(LDFLAGS) -o pd_stability_tests

test: pd_tests pd_tests_single pd_vfs_example pd_stability_tests
	./pd_tests
	./pd_tests -static-heap
	./pd_tests_single
	./pd_tests_single -static-heap
	./pd_vfs_example
	./pd_stability_tests demo-lowmem
	./pd_stability_tests gameplay-vfs
	./pd_stability_tests oom-guard

clean:
	$(RM) $(DOOM_OBJS) $(OS_OBJS) examples/Tests/tests.o libdoom.a pd_tests pd_tests_single pd_vfs_example pd_stability_tests
