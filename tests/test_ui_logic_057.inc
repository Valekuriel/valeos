/* 0.1.0-beta.8 checks: trash size text, context menu placement and the image
 * viewer renderer (rotate, zoom, fit). Included from test_ui_logic.c. */
    printf("0.1.0-beta.8 viewer and menu tests...\n");
    {
        char t[96];
        CHECK(ui_trash_size_text(0, 0, t, sizeof(t)) == 0 && strcmp(t, "Papierkorb leer") == 0);
        CHECK(ui_trash_size_text(1, 512, t, sizeof(t)) == 0 && strcmp(t, "1 Eintrag · 512 B belegt") == 0);
        CHECK(ui_trash_size_text(3, 1536, t, sizeof(t)) == 0 && strcmp(t, "3 Einträge · 1,5 KiB belegt") == 0);
        CHECK(ui_trash_size_text(2, -5, t, sizeof(t)) == 0 && strcmp(t, "2 Einträge · 0 B belegt") == 0);
        CHECK(ui_trash_size_text(0, 0, NULL, 10) == -1);
        CHECK(ui_trash_size_text(1, 1, t, 0) == -1);

        int ox = 0, oy = 0;
        ui_ctx_place(300, 200, 248, 302, 1280, 752, 30, &ox, &oy);
        CHECK(ox == 300 && oy == 200);
        ui_ctx_place(1100, 200, 248, 302, 1280, 752, 30, &ox, &oy);
        CHECK(ox == 1024 && oy == 200);
        ui_ctx_place(-50, 200, 248, 302, 1280, 752, 30, &ox, &oy);
        CHECK(ox == 8 && oy == 200);
        ui_ctx_place(300, 600, 248, 302, 1280, 752, 30, &ox, &oy);
        CHECK(ox == 300 && oy == 442);
        ui_ctx_place(300, -100, 248, 302, 1280, 752, 30, &ox, &oy);
        CHECK(ox == 300 && oy == 34);
        ui_ctx_place(600, 400, 248, 302, 800, 552, 30, &ox, &oy);
        CHECK(ox == 544 && oy == 242);
        ui_ctx_place(600, 400, 248, 302, 800, 552, 30, NULL, NULL);
        CHECK(1);

        /* 2x2 source: A=(1,0,0) B=(0,1,0) C=(0,0,1) D=(1,1,0). */
        unsigned char px[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 0};
        UiImage src = {2, 2, px}, o;
        CHECK(ui_image_decode(NULL, 0, &o) == -1);
        CHECK(ui_image_render(NULL, 0, 100, 10, 10, &o) == -1);
        CHECK(ui_image_render(&src, 0, 100, 10, 10, NULL) == -1);
        CHECK(ui_image_render(&src, 0, 100, 0, 10, &o) == -1);
        CHECK(o.rgb == NULL && o.w == 0);

        /* No rotation, 100 %: unchanged. */
        CHECK(ui_image_render(&src, 0, 100, 10, 10, &o) == 0);
        CHECK(o.w == 2 && o.h == 2 && memcmp(o.rgb, px, 12) == 0);
        ui_image_free(&o);
        /* 90 degrees clockwise: C A / D B. */
        CHECK(ui_image_render(&src, 90, 100, 10, 10, &o) == 0);
        CHECK(o.w == 2 && o.h == 2);
        CHECK(o.rgb[0] == 0 && o.rgb[2] == 1 && o.rgb[3] == 1 && o.rgb[4] == 0);
        CHECK(o.rgb[6] == 1 && o.rgb[7] == 1 && o.rgb[9] == 0 && o.rgb[10] == 1);
        ui_image_free(&o);
        /* 180 degrees: D C / B A. */
        CHECK(ui_image_render(&src, 180, 100, 10, 10, &o) == 0);
        CHECK(o.w == 2 && o.h == 2);
        CHECK(o.rgb[0] == 1 && o.rgb[1] == 1 && o.rgb[3] == 0 && o.rgb[4] == 0 && o.rgb[5] == 1);
        CHECK(o.rgb[6] == 0 && o.rgb[7] == 1 && o.rgb[9] == 1 && o.rgb[10] == 0);
        ui_image_free(&o);
        /* 270 degrees clockwise: B D / A C. */
        CHECK(ui_image_render(&src, 270, 100, 10, 10, &o) == 0);
        CHECK(o.w == 2 && o.h == 2);
        CHECK(o.rgb[0] == 0 && o.rgb[1] == 1 && o.rgb[3] == 1 && o.rgb[4] == 1 && o.rgb[5] == 0);
        CHECK(o.rgb[6] == 1 && o.rgb[7] == 0 && o.rgb[9] == 0 && o.rgb[11] == 1);
        ui_image_free(&o);
        /* 450 degrees wraps to 90; -90 wraps to 270. */
        CHECK(ui_image_render(&src, 450, 100, 10, 10, &o) == 0 && o.rgb[0] == 0 && o.rgb[2] == 1);
        ui_image_free(&o);
        CHECK(ui_image_render(&src, -90, 100, 10, 10, &o) == 0 && o.rgb[1] == 1 && o.rgb[4] == 1);
        ui_image_free(&o);
        /* 200 %: 4x4, every source pixel becomes a 2x2 block. */
        CHECK(ui_image_render(&src, 0, 200, 10, 10, &o) == 0);
        CHECK(o.w == 4 && o.h == 4);
        CHECK(o.rgb[0] == 1 && o.rgb[3] == 1 && o.rgb[6] == 0 && o.rgb[7] == 1 && o.rgb[10] == 1);
        CHECK(o.rgb[12] == 1 && o.rgb[15] == 1 && o.rgb[18] == 0 && o.rgb[19] == 1 && o.rgb[21] == 0);
        CHECK(o.rgb[24] == 0 && o.rgb[26] == 1 && o.rgb[30] == 1 && o.rgb[31] == 1);
        CHECK(o.rgb[45] == 1 && o.rgb[46] == 1 && o.rgb[47] == 0);
        ui_image_free(&o);
        /* 400 % of a 2x2 image is scaled down to fit a 3x3 box. */
        CHECK(ui_image_render(&src, 0, 400, 3, 3, &o) == 0);
        CHECK(o.w == 3 && o.h == 3);
        CHECK(o.rgb[0] == 1 && o.rgb[6] == 0 && o.rgb[7] == 1 && o.rgb[18] == 0 && o.rgb[20] == 1 && o.rgb[24] == 1);
        ui_image_free(&o);
        /* Wide image into a square box keeps the aspect ratio. */
        unsigned char wide[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 0};
        UiImage wsrc = {4, 1, wide};
        CHECK(ui_image_render(&wsrc, 0, 400, 10, 10, &o) == 0);
        CHECK(o.w == 10 && o.h == 2);
        ui_image_free(&o);
        /* 90 degree rotation of a 4x1 image gives a 1x4 image. */
        CHECK(ui_image_render(&wsrc, 90, 100, 10, 10, &o) == 0);
        CHECK(o.w == 1 && o.h == 4);
        CHECK(o.rgb[0] == 1 && o.rgb[4] == 1 && o.rgb[8] == 1 && o.rgb[9] == 1 && o.rgb[10] == 1 && o.rgb[11] == 0);
        ui_image_free(&o);
        /* Zoom below 10 % is clamped to 10 %. */
        CHECK(ui_image_render(&wsrc, 0, 1, 100, 100, &o) == 0);
        CHECK(o.w == 1 && o.h == 1);
        ui_image_free(&o);
    }
