FROM ubuntu:24.04
ARG APT_MIRROR=http://archive.ubuntu.com/ubuntu/
RUN sed -i "s|http://archive.ubuntu.com/ubuntu/|$APT_MIRROR|g; s|http://security.ubuntu.com/ubuntu/|$APT_MIRROR|g" /etc/apt/sources.list.d/ubuntu.sources \
 && apt-get -o Acquire::Retries=3 -o Acquire::http::Timeout=120 update \
 && DEBIAN_FRONTEND=noninteractive apt-get -o Acquire::Retries=3 -o Acquire::http::Timeout=120 install -y --no-install-recommends \
    gcc-arm-none-eabi binutils-arm-none-eabi libnewlib-arm-none-eabi gdb-multiarch \
    qemu-system-arm qemu-system-gui pulseaudio-utils x11-utils \
    ca-certificates curl make cmake ninja-build python3 python3-pil \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /work
