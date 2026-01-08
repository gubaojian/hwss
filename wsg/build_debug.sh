. ./config_debug.sh
rm -rf build
mkdir -p build 
cmake -B build -DCMAKE_BUILD_TYPE=Debug 
make -C build -j6
