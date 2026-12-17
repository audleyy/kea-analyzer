ARG IMAGE=debian:13-slim AS build
FROM (${IMAGE}) AS build

RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y \
    build-essential cmake pkg-config qt6-base-dev \
    libxkbcommon-dev libcurl4-openssl-dev libpq-dev dpkg-dev file

ENV LANG=C.UTF-8

WORKDIR /work
COPY . .

RUN cmake -S . -B /build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr && \
    cmake --build /build -j2 && \
    cpack --config /build/CPackConfig.cmake -G DEB -B /packages

FROM scratch

COPY --from=build /packages/*.deb /