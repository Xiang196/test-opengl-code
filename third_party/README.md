# third_party

Both dependencies are vendored so the workspace builds and runs offline.

## glad/

OpenGL 3.3 core loader generated with [GLAD 2.0.8](https://github.com/Dav1dde/glad):

```bash
python -m glad --api gl:core=3.3 \
  --extensions 'GL_KHR_debug,GL_EXT_texture_filter_anisotropic,GL_ARB_texture_filter_anisotropic,GL_KHR_parallel_shader_compile' \
  --out-path third_party/glad c
```

- `include/glad/gl.h`, `src/gl.c`, `include/KHR/khrplatform.h`
- Generated loader code is licensed under (WTFPL OR CC0-1.0) AND Apache-2.0,
  as stated in the header. The Khronos specification headers it is generated
  from are Apache-2.0.
- To add an extension or newer GL version, regenerate with `glad` and update
  the include path if the layout changes.

## stb/

`stb_image_write.h` v1.19 from [nothings/stb](https://github.com/nothings/stb).

- Public domain / MIT (dual licensed, see the end of the header).
- Used only by `src/image.cpp` to write PNG screenshots.
