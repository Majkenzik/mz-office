FROM archlinux:base-devel
RUN pacman -Syu --noconfirm --needed cmake ninja qt6-base qt6-declarative qt6-wayland qt6-svg \
    poppler-qt6 libreoffice-fresh libreoffice-fresh-sdk python adwaita-fonts ttf-liberation libarchive
WORKDIR /src
COPY CMakeLists.txt VERSION ./
COPY editor/ editor/
COPY tests/ tests/
COPY assets/ assets/
COPY prototype/sample.fods prototype/sample.fods
RUN cmake -S . -B /build -G Ninja -DCMAKE_BUILD_TYPE=Release -DLO_ROOT=/ -DBUILD_TESTING=ON \
    && cmake --build /build --parallel 2 --target mz-office editor-test \
    && ln -s /usr/lib /runtime && ln -s /build/editor-test /app && ln -s /build/pdf-edit /pdf-edit
ENV QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software LANG=C.UTF-8 HOME=/tmp \
    SAL_USE_VCLPLUGIN=svp SVL_DISABLE_ITEM_INSTANCE_MANAGER=1
WORKDIR /tmp
ENTRYPOINT ["/app"]
