# 固定版本 SDL3 的 X11 共享图像长度在窄整数中相乘；保留原有分配失败回退。
if(NOT DEFINED SDL3_SOURCE_DIR)
  message(FATAL_ERROR "SDL3_SOURCE_DIR is required")
endif()

set(EX_SDL_X11_FILE "${SDL3_SOURCE_DIR}/src/video/x11/SDL_x11toolkit.c")
file(READ "${EX_SDL_X11_FILE}" EX_SDL_X11_SOURCE)
set(EX_SDL_X11_ORIGINAL "data->shm_info.shmid = shmget(IPC_PRIVATE, data->image->bytes_per_line * data->image->height, IPC_CREAT | 0777);")
set(EX_SDL_X11_PATCHED [=[size_t image_size;
                /* ExClient: 校验共享图像长度，避免窄整数乘法溢出。 */
                if (data->image->bytes_per_line <= 0 || data->image->height <= 0 ||
                    !SDL_size_mul_check_overflow((size_t)data->image->bytes_per_line, (size_t)data->image->height, &image_size)) {
                    XDestroyImage(data->image);
                    data->image = NULL;
                    data->shm = false;
                    return;
                }
                data->shm_info.shmid = shmget(IPC_PRIVATE, image_size, IPC_CREAT | 0777);]=])

string(FIND "${EX_SDL_X11_SOURCE}" "${EX_SDL_X11_PATCHED}" EX_SDL_X11_PATCH_POSITION)
if(NOT EX_SDL_X11_PATCH_POSITION EQUAL -1)
  return()
endif()
string(FIND "${EX_SDL_X11_SOURCE}" "${EX_SDL_X11_ORIGINAL}" EX_SDL_X11_ORIGINAL_POSITION)
if(EX_SDL_X11_ORIGINAL_POSITION EQUAL -1)
  message(FATAL_ERROR "unexpected SDL3 X11 source; review the pinned dependency patch")
endif()

string(REPLACE "${EX_SDL_X11_ORIGINAL}" "${EX_SDL_X11_PATCHED}" EX_SDL_X11_SOURCE "${EX_SDL_X11_SOURCE}")
file(WRITE "${EX_SDL_X11_FILE}" "${EX_SDL_X11_SOURCE}")
