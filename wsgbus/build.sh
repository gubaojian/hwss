## source config.sh
. ./config.sh
rm -rf build
mkdir -p build 
cmake -DCMAKE_BUILD_TYPE=Release -B build 
## cmake -DCMAKE_BUILD_TYPE=Debug -B build 
make -C build -j6
