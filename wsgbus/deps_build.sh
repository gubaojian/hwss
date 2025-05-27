cd third_party/uWebSockets
cd uSockets
## boringssl暂时不需要，统一openssl和websocketpp统一
## cd boringssl
## mkdir -p build
## cmake -B build -DCMAKE_BUILD_TYPE=Release
## make -C build -j4
## cd ..
## uSockets with openssl
make WITH_OPENSSL=1
## make uWebSockets 
cd ..

cd libdeflate
rm -rf build
mkdir -p build
cmake -B build && cmake --build build
cd ..

make WITH_OPENSSL=1
cd ..
cd zlib-1.2.12
./configure
make -j4
cd ..