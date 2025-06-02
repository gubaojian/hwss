. ./config.sh
cd third_party/uWebSockets
cd uSockets

##cd boringssl
##rm -rf build
##mkdir -p build
##cmake -B build -DCMAKE_BUILD_TYPE=Release
##make -C build -j4
##cd ..

## uSockets with openssl CFLAGS="-I/home/efurture/wsgdeps/openssl/include" CXXFLAGS="-I/home/efurture/wsgdeps/openssl/include" LDFLAGS="-L/home/efurture/wsgdeps/openssl/lib64/ -lcrypto -lssl"
make WITH_OPENSSL=1 
## make uWebSockets WITH_ZLIB=0
cd ..
## uWebsockets都是头文件，没必要make
## make WITH_OPENSSL=1
cd ..
cd libuuid-1.0.3
./configure
make -j2
cd ..
cd zlib-1.3.1
./configure
make -j4
cd ..
