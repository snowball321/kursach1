FROM debian:bookworm-slim AS runtime
RUN apt-get update && apt-get install -y --no-install-recommends \
      libqt6widgets6 qt6-qpa-plugins libssl3 fonts-dejavu-core libqrencode4 \
    && rm -rf /var/lib/apt/lists/*

FROM runtime AS toolchain
RUN apt-get update && apt-get install -y --no-install-recommends \
      g++ cmake make qt6-base-dev libssl-dev libqrencode-dev xvfb xauth \
    && rm -rf /var/lib/apt/lists/*
FROM toolchain AS build
RUN --mount=type=bind,source=.,target=/src,readonly \
    cmake -S /src -B /build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
    && cmake --build /build --parallel 2 \
    && xvfb-run -a ctest --test-dir /build --output-on-failure \
    && cmake --install /build --strip

FROM runtime AS desktop
COPY --from=build /usr/local/bin/session_quality /usr/local/bin/session_quality
RUN groupadd --gid 1000 journal && useradd --uid 1000 --gid 1000 --create-home journal \
    && install -d -m 0700 -o journal -g journal /data
ENV LANG=C.UTF-8 QT_X11_NO_MITSHM=1
USER journal
WORKDIR /home/journal
VOLUME ["/data"]
ENTRYPOINT ["/usr/local/bin/session_quality", "--data-dir", "/data"]
