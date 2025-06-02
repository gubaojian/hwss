## source config.sh
. ./config.sh
rm -rf xbuild
mkdir -p xbuild
cmake -G Xcode -B xbuild
make -C xbuild 
