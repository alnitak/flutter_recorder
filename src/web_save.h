#ifndef WEB_SAVE_H
#define WEB_SAVE_H

#ifdef __EMSCRIPTEN__

#include <cstddef>
#include <emscripten.h>

namespace WriteAudio
{
    /// Gives the [size] bytes at [data] to the browser, to be saved as [name].
    ///
    /// Where the browser has a save picker the user chooses the place.
    /// Without one the file is downloaded. It is downloaded too when the
    /// picker is refused, as a browser does outside a click or a key press,
    /// and when the writing fails: the recording is not lost. Nothing is
    /// saved when the user closes the picker.
    ///
    /// [extensions] are the ones the picker offers, separated by commas.
    inline void saveFileFromBrowser(const void *data, size_t size,
                                    const char *name, const char *mimeType,
                                    const char *description,
                                    const char *extensions)
    {
        EM_ASM({
            const mimeType = UTF8ToString($3);
            const blob = new Blob([new Uint8Array(HEAPU8.subarray($0, $0 + $1))], { type: mimeType });
            const name = UTF8ToString($2);
            const download = () => {
                const url = URL.createObjectURL(blob);
                const link = document.createElement('a');
                link.href = url;
                link.download = name;
                link.click();
                URL.revokeObjectURL(url);
            };
            if (!window.showSaveFilePicker) {
                download();
                return;
            }
            window.showSaveFilePicker({
                suggestedName: name,
                types: [{ description: UTF8ToString($4), accept: { [mimeType]: UTF8ToString($5).split(',') } }],
            }).then(handle => handle.createWritable())
              .then(writable => writable.write(blob).then(() => writable.close()))
              .catch(err => {
                  // The user closed the picker.
                  if (err && err.name === 'AbortError') return;
                  console.warn('flutter_recorder: the save picker failed, the file is downloaded.', err);
                  download();
              });
        }, data, size, name, mimeType, description, extensions);
    }
} // namespace WriteAudio

#endif // __EMSCRIPTEN__

#endif // WEB_SAVE_H
