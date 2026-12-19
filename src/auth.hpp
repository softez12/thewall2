bool Auth::remove_chat(const std::string& name) {
    if (name.empty()) return false;
    std::ifstream in(chats_path());
    if (!in) return false;

    std::vector<ChatItem> items;
    std::string n, p, d, i;
    while (std::getline(in, n) && std::getline(in, p)) {
        if (!std::getline(in, d)) d = "";
        if (!std::getline(in, i)) i = "";
        if (!n.empty()) items.push_back({ n, p, d, i });
    }
    in.close();

    std::vector<ChatItem> kept;
    bool removed = false;
    for (auto& it : items) {
        if (it.name == name) { removed = true; continue; }
        kept.push_back(it);
    }
    if (!removed) return false;

    std::ofstream out(chats_path(), std::ios::trunc);
    if (!out) return false;
    for (auto& it : kept) {
        out << it.name << "\n" << it.filePath << "\n" << it.desc << "\n" << it.imagePath << "\n";
    }
    return true;
}
