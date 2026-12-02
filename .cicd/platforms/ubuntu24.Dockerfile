FROM ubuntu:noble
ENV TZ="America/New_York"
ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update
RUN apt-get install -y \
    lsb-release \
    wget \
    software-properties-common \
    gnupg
RUN add-apt-repository ppa:deadsnakes/ppa -y
RUN apt-get update

RUN apt-get update && apt-get upgrade -y && \
    apt-get install -y build-essential      \
    cmake                \
    git                  \
    jq                   \
    libcurl4-openssl-dev \
    libgmp-dev           \
    ninja-build          \
    python3-numpy        \
    file                 \
    zlib1g-dev           \
    zstd                 \
    curl                 \
    zip                  \
    unzip                \
    tar                  \
    sudo                 \
    golang               \
    python3-dev          \
    libffi-dev           \
    libedit-dev          \
    libxml2-dev          \
    libncurses-dev       \
    libtinfo-dev         \
    libzstd-dev          \
    libssl-dev           \
    ccache               \
    gcc-10               \
    g++-10               \
    rpm                  \
    autoconf automake libtool

RUN wget -qO /usr/share/keyrings/apt-llvm.asc https://apt.llvm.org/llvm-snapshot.gpg.key && \
    echo "deb [signed-by=/usr/share/keyrings/apt-llvm.asc] https://apt.llvm.org/noble/ llvm-toolchain-noble-23 main" > /etc/apt/sources.list.d/apt-llvm.list && \
    apt-get update && \
    apt-get install -y -t llvm-toolchain-noble-23 \
        clang-23 llvm-23-dev libclang-23-dev libclang-rt-23-dev lld-23 patchelf

ENV CC=/usr/bin/clang-23
ENV CXX=/usr/bin/clang++-23
ENV CMAKE_MAKE_PROGRAM=/usr/bin/ninja
