rm -rf xbuild
mkdir -p xbuild
## debug build
cmake -G Xcode -B xbuild
make -C xbuild 
