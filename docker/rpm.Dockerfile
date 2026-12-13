ARG IMAGE=fedora:44
FROM ${IMAGE} AS build

RUN dnf install -y gcc-c++ cmake make pkgconf-pkg-config qt6-qtbase-devel \
    libxkbcommon-devel libcurl-devel libpq-devel rpm-build

WORKDIR /work
COPY . .

RUN cmake -S . -B /build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr && \
    cmake --build /build -j2 && \
    cpack --config /build/CPackConfig.cmake -G RPM -B /packages

FROM scratch
COPY --from=build /packages/*.rpm /
