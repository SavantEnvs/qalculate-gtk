# syntax=docker/dockerfile:1.7
#
# Commit image for qalculate-gtk (GTK front end of Qalculate!). The fuzz targets drive the GNOME Shell
# search provider's own code (src/searchprovider.cc) in-process; it needs libqalculate >= 5.6, which
# Debian ships too old, so a pinned libqalculate release is built static under /opt/toolchains/deps.
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

USER root
RUN [ -n "$SOURCE_DATE_EPOCH" ] && repro-sources-list.sh || true ; \
    apt-get update && apt-get install -yq --no-install-recommends \
        ca-certificates curl pkg-config intltool gettext libgtk-3-dev libglib2.0-dev-bin \
        libxml2-dev libxml2-utils libgmp-dev libmpfr-dev libicu-dev libcurl4-gnutls-dev \
 && rm -rf /var/lib/apt/lists/*

# libqalculate (the math engine qalculate-gtk links), static, uninstrumented, DWARF 3. Its global
# definitions XML land under $d/share/qalculate, which the static lib's PACKAGE_DATA_DIR points at.
ARG LIBQALCULATE_VER=5.13.2
ARG LIBQALCULATE_SHA256=81af6c54018d5cbc9ce4df5a82c3ffb7b195193d72dcabb904f522b69936f3e6
RUN d=/opt/toolchains/deps/libqalculate-${LIBQALCULATE_VER} && mkdir -p "$d/src" /tmp/dep-build \
 && curl -fsSL --retry 5 --retry-all-errors --retry-delay 5 -o /tmp/dep.tgz \
      https://github.com/Qalculate/libqalculate/releases/download/v${LIBQALCULATE_VER}/libqalculate-${LIBQALCULATE_VER}.tar.gz \
 && echo "${LIBQALCULATE_SHA256}  /tmp/dep.tgz" | sha256sum -c - \
 && tar -xzf /tmp/dep.tgz --strip-components=1 -C "$d/src" && cd /tmp/dep-build \
 && "$d/src/configure" --prefix="$d" --disable-shared --enable-static --without-readline \
      CC=clang CXX=clang++ CFLAGS="-O2 -g -gdwarf-3" CXXFLAGS="-O2 -g -gdwarf-3" \
 && make -j"$(nproc)" install \
 && cd / && rm -rf /tmp/dep-build /tmp/dep.tgz && chmod -R a+rX "$d"

USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

RUN if [ -x /opt/mayhem/ccache/prefill ]; then /opt/mayhem/ccache/prefill bash mayhem/build.sh; \
    else bash mayhem/build.sh; fi

RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
