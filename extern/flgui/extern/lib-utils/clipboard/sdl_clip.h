namespace {
// 1. Коллбэк отправки: возвращает всю готовую строку со списком файлов
const void* SDLCALL OnClipboardData(void* userdata, const char* mime_type, size_t* size) {
    if (SDL_strcmp(mime_type, "text/uri-list") == 0) {
        // Указатель userdata содержит готовую строку со всеми файлами
        auto* shared_string = static_cast<std::string*>(userdata);
        *size = shared_string->length();
        return shared_string->c_str();
    }
    return nullptr;
}

// 2. Коллбэк очистки памяти
void SDLCALL OnClipboardCleanup(void* userdata) {
    if (userdata) {
        delete static_cast<std::string*>(userdata);
        SDL_Log("Память для списка файлов успешно очищена.");
    }
}

}  // namespace

void PanelInfo::copy_files_to_clip() {
    unique_ptr<string> clipboard_data{new string()};
    for (auto&& el : EnumSelected()) {
        *clipboard_data += std::format("file:///{}\r\n", el.path.string());
    }
    const char* mime_types[] = {"text/uri-list"};
    SDL_SetClipboardData(OnClipboardData, OnClipboardCleanup, clipboard_data.release(), mime_types, 1);
}