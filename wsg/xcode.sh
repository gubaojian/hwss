## source config.sh
. ./config.sh
rm -rf xbuild
mkdir -p xbuild
## debug build
cmake -G Xcode -B xbuild -DCMAKE_BUILD_TYPE=Debug 
make -C xbuild
