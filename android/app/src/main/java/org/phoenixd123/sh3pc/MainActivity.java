package org.phoenixd123.sh3pc;

import org.libsdl.app.SDLActivity;

/* SDLActivity loads the app's shared libraries: SDL2 (the bundled SDL build) and main (the port, built as libmain.so). */
public class MainActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL2", "main"};
    }
}
