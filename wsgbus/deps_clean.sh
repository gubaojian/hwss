cd third_party/uWebSockets
cd uSockets
cd boringssl
rm -rf build
cd .. 
cd ..
make clean
cd uSockets
make clean
cd ..
cd ..
cd zlib-1.2.12
make clean
cd ..