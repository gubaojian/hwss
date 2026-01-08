. ./config_debug.sh
cd third_party/uWebSockets
##make clean
cd uSockets
## cd boringssl
## mkdir -p build
## cmake -B build -DCMAKE_BUILD_TYPE=Release
## make -C build -j4
## cd ..、
## uSockets with openssl
make clean
make WITH_OPENSSL=1 WITH_DEBUG=1
## make uWebSockets WITH_ZLIB=0
cd ..
##make WITH_OPENSSL=1 WITH_DEBUG=1
cd ..
cd libuuid-1.0.3
##./configure
##make -j2
cd ..
cd zlib-1.3.1
##./configure
##make -j4
cd ..
