# Runs our own build without a real screen. Built on the compiler image, which stays as it is.
FROM uplink-mod-gcc

RUN export DEBIAN_FRONTEND=noninteractive \
 && apt-get update \
 && apt-get install -y --no-install-recommends xvfb libgl1-mesa-dri mesa-utils imagemagick \
 && rm -rf /var/lib/apt/lists/*

COPY start.sh /start.sh
WORKDIR /game
ENTRYPOINT ["bash", "/start.sh"]
