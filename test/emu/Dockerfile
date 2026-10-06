# mGBA's headless frontend with Lua scripting, built from source (the release
# builds have no headless frontend). Runs the real ROM under scripted input.
FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
      build-essential cmake git ca-certificates pkg-config \
      liblua5.4-dev libpng-dev zlib1g-dev && rm -rf /var/lib/apt/lists/*
ARG MGBA_COMMIT=3a5e34be33dc7f8f707e5bc9db69e8a430046f21
RUN git clone https://github.com/mgba-emu/mgba.git /mgba && \
    cd /mgba && git checkout $MGBA_COMMIT
# the headless frontend draws nowhere; give the core a video buffer so scripts
# can take screenshots
RUN sed -i 's|^\tcore->init(core);$|\tcore->init(core);\n\t{ unsigned w, h; core->baseVideoSize(core, \&w, \&h); core->setVideoBuffer(core, calloc(w * h, sizeof(mColor)), w); }|' \
      /mgba/src/platform/headless-main.c && grep -q setVideoBuffer /mgba/src/platform/headless-main.c
RUN cmake -S /mgba -B /build -DCMAKE_BUILD_TYPE=Release \
      -DBUILD_QT=OFF -DBUILD_SDL=OFF -DBUILD_HEADLESS=ON -DBUILD_SHARED=OFF -DBUILD_STATIC=ON \
      -DBUILD_GL=OFF -DBUILD_GLES2=OFF -DBUILD_GLES3=OFF -DUSE_EPOXY=OFF \
      -DUSE_FFMPEG=OFF -DUSE_SQLITE3=OFF -DUSE_LIBZIP=OFF -DUSE_LZMA=OFF \
      -DUSE_ELF=OFF -DUSE_DISCORD_RPC=OFF -DUSE_EDITLINE=OFF \
      -DENABLE_SCRIPTING=ON -DUSE_LUA=ON && \
    cmake --build /build -j8 --target mgba-headless

FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends \
      liblua5.4-0 libpng16-16 zlib1g && rm -rf /var/lib/apt/lists/*
COPY --from=build /build/mgba-headless /usr/local/bin/mgba-headless
