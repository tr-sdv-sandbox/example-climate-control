# Build stage - install dependencies and build example-climate-control
FROM debian:bookworm-slim AS builder

# Install build tools and dependencies
RUN apt-get update && apt-get install -y \
    g++ \
    cmake \
    make \
    git \
    ca-certificates \
    libssl-dev \
    libprotobuf-dev \
    protobuf-compiler \
    protobuf-compiler-grpc \
    libgrpc++-dev \
    libgrpc-dev \
    libgoogle-glog-dev \
    libyaml-cpp-dev \
    nlohmann-json3-dev \
    libgtest-dev \
    pkg-config \
    curl \
    && rm -rf /var/lib/apt/lists/*

# Clone and build libvss-types
WORKDIR /tmp/libvss-types
RUN git clone --depth 1 https://github.com/tr-sdv-sandbox/libvss-types.git . && \
    mkdir -p build && cd build && \
    cmake -DCMAKE_BUILD_TYPE=Release \
          -DVSS_TYPES_BUILD_TESTS=OFF \
          -DVSS_TYPES_BUILD_EXAMPLES=OFF \
          -DCMAKE_INSTALL_PREFIX=/usr/local \
          .. && \
    make -j$(nproc) && \
    make install && \
    ldconfig && \
    cd / && rm -rf /tmp/libvss-types

# Clone and build libkuksa-cpp
WORKDIR /tmp/libkuksa-cpp
RUN git clone --depth 1 https://github.com/tr-sdv-sandbox/libkuksa-cpp.git . && \
    mkdir -p build && cd build && \
    cmake -DCMAKE_BUILD_TYPE=Release \
          -DBUILD_EXAMPLES=OFF \
          -DBUILD_TESTS=OFF \
          -DCMAKE_INSTALL_PREFIX=/usr/local \
          -DCMAKE_PREFIX_PATH=/usr/local \
          .. && \
    make -j$(nproc) && \
    make install && \
    ldconfig && \
    cd / && rm -rf /tmp/libkuksa-cpp

# Copy application source
COPY . /app/
WORKDIR /app

# Build the application
RUN rm -rf build && mkdir -p build && cd build && \
    cmake -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_PREFIX_PATH=/usr/local \
          .. && \
    make -j$(nproc) && \
    strip --strip-all example-climate-control

# Runtime stage - minimal runtime image
FROM debian:bookworm-slim

# Install only runtime dependencies
RUN apt-get update && apt-get install -y --no-install-recommends \
    libssl3 \
    libprotobuf32 \
    libgrpc++1.51 \
    libgoogle-glog0v6 \
    ca-certificates \
    && rm -rf /var/lib/apt/lists/* \
    && rm -rf /usr/share/doc/* \
    && rm -rf /usr/share/man/* \
    && rm -rf /usr/share/locale/* \
    && find /var/log -type f -delete

# Copy the stripped binary from builder
COPY --from=builder /app/build/example-climate-control /usr/local/bin/

# Copy shared libraries from builder stage
COPY --from=builder /usr/local/lib/*.so* /usr/local/lib/

# Copy VSS extensions configuration
COPY --from=builder /app/vss_extensions.json /app/

# Update library cache
RUN ldconfig

# Create non-root user
RUN useradd -m -u 1000 -s /bin/false appuser

# Set working directory
WORKDIR /app
RUN chown appuser:appuser /app

# Switch to non-root user
USER appuser

# Set default environment variables
ENV KUKSA_ADDRESS=localhost \
    KUKSA_PORT=55555

# Entry point
ENTRYPOINT ["/usr/local/bin/example-climate-control"]
