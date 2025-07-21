rm -rf build
rm -rf cmake-build-debug
rm -rf cmake-build-release

cd third_party/uWebSockets
cd uSockets
make clean
cd ..
make clean
cd ..
cd libuuid-1.0.3
make clean
cd ..
cd zlib-1.3.1
make clean
cd ..
cd ..
