rm -rf xbuild
mkdir -p xbuild 
cmake -G Xcode -DCMAKE_BUILD_TYPE=Release -B xbuild 
## cmake -DCMAKE_BUILD_TYPE=Debug -B xbuild 
make -C xbuild 