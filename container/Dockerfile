# An old compiler on an old Ubuntu, so that the game runs on most Linux systems.
FROM ubuntu@sha256:eb70667a801686f914408558660da753cde27192cd036148e58258819b927395

COPY debs.sha256 /debs/
WORKDIR /debs
RUN export DEBIAN_FRONTEND=noninteractive \
 && apt-get update \
 && apt-get install -y --no-install-recommends ca-certificates curl \
 && awk '{print $2}' debs.sha256 | while read -r name; do \
      curl -fsSL --retry 3 -O "https://launchpad.net/ubuntu/+archive/primary/+files/$name" || exit 1; \
    done \
 && sha256sum --check --strict debs.sha256 \
 && apt-get install -y --no-install-recommends ./*.deb \
      libc6-dev libgl1-mesa-dev libglu1-mesa-dev freeglut3-dev libsdl1.2-dev \
 && apt-mark hold gcc-7-base cpp-7 gcc-7 g++-7 libgcc-7-dev libstdc++-7-dev \
 && rm -rf /debs/*.deb /var/lib/apt/lists/*

# Libraries the game links against. Their versions are listed in packages.txt.
RUN export DEBIAN_FRONTEND=noninteractive \
 && apt-get update \
 && apt-get install -y --no-install-recommends \
      libsdl-mixer1.2-dev libsdl-image1.2-dev libtiff-dev libjpeg-dev libpng-dev \
      libsqlite3-dev libxrandr-dev make \
 && rm -rf /var/lib/apt/lists/*

WORKDIR /tree
