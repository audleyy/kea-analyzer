ARG IMAGE=archlinux:base-devel
FROM ${IMAGE} AS build

RUN pacman -Syu --noconfirm cmake pkgconf qt6-base curl postgresql polkit ca-certificates && \
    useradd -m builder

WORKDIR /home/builder/project
COPY --chown=builder:builder . .
WORKDIR /home/builder/project/packaging
RUN chown builder:builder .
USER builder
RUN makepkg

FROM scratch
COPY --from=build /home/builder/project/packaging/kea-analyzer-*.pkg.tar.zst /
