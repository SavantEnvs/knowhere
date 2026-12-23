# syntax=docker/dockerfile:1.7
# Commit image for knowhere (Zilliz vector search library). Conan resolves knowhere's dependencies;
# the whole closure is built once into /opt/toolchains/conan (CONAN_HOME) so mayhem/build.sh runs offline.
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

USER root
RUN if [ -n "$SOURCE_DATE_EPOCH" ]; then repro-sources-list.sh || true; fi; \
    apt-get update && apt-get install -yq --no-install-recommends \
      python3-venv python3-pip libaio-dev libssl-dev pkg-config gfortran git ca-certificates curl \
    && rm -rf /var/lib/apt/lists/*
RUN python3 -m venv /opt/toolchains/conan-venv \
 && /opt/toolchains/conan-venv/bin/pip install -q 'conan==2.28.0' || /opt/toolchains/conan-venv/bin/pip install -q 'conan>=2,<3'
ENV PATH=/opt/toolchains/conan-venv/bin:$PATH \
    CONAN_HOME=/opt/toolchains/conan

# knowhere's own CMake FetchContent's milvus-common at this pinned commit: cache it (SPEC 6.2 item 19).
ARG MILVUS_COMMON_REV=2d0a6d5bf253add848bb41282f2f4dd8e834d6c9
RUN d=/opt/toolchains/deps/milvus-common-${MILVUS_COMMON_REV} && mkdir -p "$d" \
 && git clone -q https://github.com/zilliztech/milvus-common.git "$d/src" \
 && git -C "$d/src" checkout -q ${MILVUS_COMMON_REV} && chmod -R a+rX "$d"

# Conan dependency closure (built from source: milvus's remote has no binaries for this toolchain).
RUN conan profile detect --force \
 && conan remote add default-conan-local2 https://milvus01.jfrog.io/artifactory/api/conan/default-conan-local2
COPY conanfile.py /tmp/conan-deps/conanfile.py
RUN cd /tmp/conan-deps && conan install . -of /tmp/conan-deps/out \
      -s compiler.libcxx=libstdc++11 -s build_type=Release -s compiler.cppstd=20 -s:b compiler.cppstd=20 \
      -o '&:with_diskann=False' -c tools.build:jobs=$(nproc) --build=missing \
 && chown -R 2000:2000 /opt/toolchains/conan && rm -rf /tmp/conan-deps

RUN apt-get update && apt-get install -yq --no-install-recommends libomp-19-dev && rm -rf /var/lib/apt/lists/*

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
