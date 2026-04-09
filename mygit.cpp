#include <iostream>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <openssl/sha.h>
#include <unordered_map>
#include <string>
#include <vector>
#include <set>

using namespace std;
using namespace std::filesystem;
namespace fs = std::filesystem;

//./mygit init
void createDirectories(const std::string &path) {
    // Creates necessary subdirectories and index files for the repository
    if (std::filesystem::create_directory(path)) {
        std::filesystem::create_directory(path + "/objects");
        std::filesystem::create_directory(path + "/refs");

        std::ofstream indexFile(path + "/index");
        std::ofstream headFile(path + "/HEAD");

        if (indexFile.is_open() && headFile.is_open()) {
            headFile << "ref: refs/heads/master\n";
            std::cout << "Initialized empty .mygit repository in " << path << "\n";
        } else {
            std::cerr << "Error: could not create index or HEAD files\n";
        }

        indexFile.close();
        headFile.close();
    } else {
        std::cerr << "Error: failed to create " << path << " directory\n";
    }
}

void init() {
    const std::string gitDirectory = ".mygit";

    if (std::filesystem::exists(gitDirectory)) {
        std::cerr << "Error: .mygit repository already exists in the current directory\n";
        return;
    }

    createDirectories(gitDirectory);
}


//./mygit hash-object abc.txt, ./mygit hash-object -w abc.txt
// Function to compute SHA-1 hash of a file's contents
string computeSHA1(const string &filePath) {
    ifstream file(filePath, ios::binary);
    if (!file) {
        cerr << "Error: Unable to open file " << filePath << "\n";
        return "";
    }

    ostringstream oss;
    oss << file.rdbuf();
    string fileContents = oss.str();

    unsigned char hash[SHA_DIGEST_LENGTH];
    SHA1(reinterpret_cast<const unsigned char *>(fileContents.c_str()), fileContents.size(), hash);

    ostringstream hashStr;
    hashStr << std::hex << std::setfill('0');
    for (int i = 0; i < SHA_DIGEST_LENGTH; ++i) {
        hashStr << std::setw(2) << static_cast<int>(hash[i]);
    }
    return hashStr.str();
}

// Function to write the file as a blob in the .mygit/objects directory
void writeBlob(const string &filePath, const string &sha1Hash) {
    ifstream file(filePath, ios::binary);
    if (!file) {
        cerr << "Error: Unable to open file " << filePath << "\n";
        return;
    }

    ostringstream oss;
    oss << file.rdbuf();
    string fileContents = oss.str();

    string blobDir = ".mygit/objects/" + sha1Hash.substr(0, 2);
    
    // Create the directory if it doesn't exist
    if (!filesystem::exists(blobDir) && !filesystem::create_directory(blobDir)) {
        cerr << "Error: Unable to create directory " << blobDir << "\n";
        return;
    }
    
    string blobFile = blobDir + "/" + sha1Hash.substr(2);
    
    // Check if the blob file already exists
    if (filesystem::exists(blobFile)) {
        cout << "Blob object already exists: " << blobFile << "\n";
        return;
    }

    ofstream outFile(blobFile, ios::binary);
    if (!outFile) {
        cerr << "Error: Unable to create blob file " << blobFile << "\n";
        return;
    }
    outFile << fileContents;
    cout << "Blob object stored: " << blobFile << "\n";
}

//.mygit cat-file -p/-s/-t <SHA>
// Function to compute SHA-1 hash of a string
std::string cat_computeSHA1(const std::string &data) {
    unsigned char hash[SHA_DIGEST_LENGTH];
    SHA1(reinterpret_cast<const unsigned char *>(data.c_str()), data.size(), hash);

    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (int i = 0; i < SHA_DIGEST_LENGTH; ++i) {
        oss << std::setw(2) << static_cast<int>(hash[i]);
    }
    return oss.str();
}

// Function to load an object from the .mygit/objects directory
std::string loadObject(const std::string &sha) {
    std::string path = ".mygit/objects/" + sha.substr(0, 2) + "/" + sha.substr(2);
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Object not found: " + sha);
    }
    std::ostringstream contentStream;
    contentStream << file.rdbuf();
    return contentStream.str();
}

// Function to determine the type of an object
std::string determineObjectType(const std::string &content) {
    return (content.find("tree") == std::string::npos) ? "blob" : "tree";
}

// Function for cat-file command
void catFile(const std::string &flag, const std::string &sha) {
    try {
        std::string content = loadObject(sha);
        if (flag == "-p") {
            std::cout << content;
        } else if (flag == "-s") {
            std::cout << "Size: " << content.size() << " bytes" << std::endl;
        } else if (flag == "-t") {
            std::cout << "Type: " << determineObjectType(content) << std::endl;
        } else {
            std::cerr << "Invalid flag. Use -p, -s, or -t." << std::endl;
        }
    } catch (const std::runtime_error &e) {
        std::cerr << e.what() << std::endl;
    }
}

// Function to save an object in .mygit/objects
std::string cat_saveObject(const std::string &content) {
    std::string sha1Hash = computeSHA1(content);
    std::string dirPath = ".mygit/objects/" + sha1Hash.substr(0, 2);
    std::string filePath = dirPath + "/" + sha1Hash.substr(2);

    fs::create_directories(dirPath);
    std::ofstream outFile(filePath, std::ios::binary);
    if (!outFile) {
        std::cerr << "Error: Unable to create object file at " << filePath << std::endl;
        return "";
    }
    outFile << content;
    return sha1Hash;
}

// Function to capture directory structure for write-tree command
void captureTree(const fs::path &directory, std::unordered_map<std::string, std::string> &tree) {
    for (const auto &entry : fs::recursive_directory_iterator(directory)) {
        if (entry.is_regular_file()) {
            std::ifstream file(entry.path(), std::ios::binary);
            std::ostringstream contentStream;
            contentStream << file.rdbuf();
            std::string fileHash = cat_saveObject(contentStream.str());

            std::string relativePath = fs::relative(entry.path(), directory).string();
            tree[relativePath] = "blob:" + fileHash;
        } else if (entry.is_directory()) {
            std::string relativePath = fs::relative(entry.path(), directory).string();
            tree[relativePath] = "tree";
        }
    }
}

// Function for write-tree command
void cat_writeTree() {
    std::unordered_map<std::string, std::string> directoryTree;
    captureTree(".", directoryTree);

    std::ostringstream serializedStream;
    for (const auto &[path, type] : directoryTree) {
        serializedStream << path << ":" << type << "\n";
    }

    std::string treeHash = cat_saveObject(serializedStream.str());
    std::cout << "Tree object SHA-1: " << treeHash << std::endl;
}

// ./mygit write-tree
// Function to compute SHA-1 hash
std::string writeTree_computeSHA1(const std::string &data) {
    unsigned char hash[SHA_DIGEST_LENGTH];
    SHA1(reinterpret_cast<const unsigned char *>(data.c_str()), data.size(), hash);

    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (int i = 0; i < SHA_DIGEST_LENGTH; ++i) {
        oss << std::setw(2) << static_cast<int>(hash[i]);
    }
    return oss.str();
}

// Function to save data and create SHA-1 based path
std::string saveObject(const std::string &data) {
    std::string hash = writeTree_computeSHA1(data);
    std::string dir = ".mygit/objects/" + hash.substr(0, 2);
    std::string path = dir + "/" + hash.substr(2);

    fs::create_directories(dir); // Ensure directory exists

    std::ofstream outFile(path, std::ios::binary);
    if (!outFile) {
        throw std::runtime_error("Failed to save object at: " + path);
    }
    outFile << data;
    outFile.close();

    return hash;
}

// Recursive function to capture the directory structure
std::string captureTree(const fs::path &directory) {
    std::ostringstream serializedTree;

    for (const auto &entry : fs::directory_iterator(directory)) {
        std::string relativePath = fs::relative(entry.path(), directory).string();
        
        if (entry.is_regular_file()) {
            std::ifstream file(entry.path(), std::ios::binary);
            std::ostringstream contentStream;
            contentStream << file.rdbuf();
            std::string fileHash = saveObject(contentStream.str());
            serializedTree << "100644 blob " << fileHash << " " << relativePath << "\n";
        } else if (entry.is_directory()) {
            std::string subTreeHash = captureTree(entry.path()); // Recursively capture subdirectory
            serializedTree << "040000 tree " << subTreeHash << " " << relativePath << "\n";
        }
    }

    return saveObject(serializedTree.str()); // Save the serialized tree and return its hash
}

// Main function for write-tree command
void writeTree() {
    if (!fs::exists(".mygit")) {
        std::cerr << "Error: .mygit repository not initialized. Run './mygit init' first.\n";
        return;
    }

    try {
        std::string treeHash = captureTree("."); // Save and get SHA-1 hash for the root tree
        std::cout << "Tree object SHA-1: " << treeHash << std::endl;
    } catch (const std::exception &e) {
        std::cerr << e.what() << std::endl;
    }
}

// ./mygit ls-tree <SHA>, ./mygit ls-tree --name-only <SHA>
void listTree(const std::string &treeSha, bool nameOnly) {
    std::string treeFile = ".mygit/objects/" + treeSha.substr(0, 2) + "/" + treeSha.substr(2);

    if (!fs::exists(".mygit")) {
        std::cerr << "Error: .mygit repository not initialized. Run './mygit init' first.\n";
        return;
    }

    std::ifstream file(treeFile, std::ios::binary);
    if (!file) {
        std::cerr << "Error: Unable to open tree object file " << treeFile << "\n";
        return;
    }

    std::string line;
    while (std::getline(file, line)) {
        std::istringstream iss(line);
        std::string permissions, type, sha, name;

        // Ensure we correctly extract each part of the entry
        if (!(iss >> permissions >> type >> sha >> name)) {
            std::cerr << "Error: Invalid tree object format in " << treeFile << "\n";
            return;
        }

        if (nameOnly) {
            std::cout << name << "\n";  // Print only the name
        } else {
            std::cout << permissions << " " << type << " " << sha << " " << name << "\n";
        }
    }
}

// ./mygit add ., ./mygit add abc.txt def.txt ... etc
// Function to compute SHA-1 hash of given content
std::string addFiles_computeSHA1(const std::string &content) {
    unsigned char hash[SHA_DIGEST_LENGTH];
    SHA1(reinterpret_cast<const unsigned char *>(content.c_str()), content.size(), hash);

    std::ostringstream hashStr;
    hashStr << std::hex << std::setfill('0');
    for (int i = 0; i < SHA_DIGEST_LENGTH; ++i) {
        hashStr << std::setw(2) << static_cast<int>(hash[i]);
    }
    return hashStr.str();
}

// Function to write a blob object to .mygit/objects
void addFiles_writeBlob(const std::string &content, const std::string &sha1Hash) {
    std::string blobDir = ".mygit/objects/" + sha1Hash.substr(0, 2);
    std::string blobFile = blobDir + "/" + sha1Hash.substr(2);

    if (!std::filesystem::exists(blobFile)) { // Only write if blob does not exist
        std::filesystem::create_directories(blobDir);

        std::ofstream outFile(blobFile, std::ios::binary);
        if (!outFile) {
            std::cerr << "Error: Unable to create blob file " << blobFile << "\n";
            return;
        }
        outFile << content;
        outFile.close();
    }
}

// Function to check if a file is already in the index
bool isFileInIndex(const std::string &filePath, const std::string &sha1Hash) {
    std::ifstream indexFile(".mygit/index");
    if (!indexFile) return false;

    std::string line;
    while (std::getline(indexFile, line)) {
        std::istringstream iss(line);
        std::string existingFilePath, existingSha;
        if (iss >> existingFilePath >> existingSha) {
            if (existingFilePath == filePath && existingSha == sha1Hash) {
                return true; // File is already in the index
            }
        }
    }
    return false;
}

// Function to add a single file to the staging area (index)
void addFileToIndex(const std::string &filePath) {
    std::ifstream file(filePath, std::ios::binary);
    if (!file) {
        std::cerr << "Error: Unable to open file " << filePath << "\n";
        return;
    }

    std::ostringstream oss;
    oss << file.rdbuf();
    std::string fileContents = oss.str();
    std::string sha1Hash = addFiles_computeSHA1(fileContents);

    if (!isFileInIndex(filePath, sha1Hash)) {
        addFiles_writeBlob(fileContents, sha1Hash);

        // Append to the index file
        std::ofstream indexFile(".mygit/index", std::ios::app);
        if (!indexFile) {
            std::cerr << "Error: Unable to open index file\n";
            return;
        }
        indexFile << filePath << " " << sha1Hash << "\n";
        std::cout << "Added " << filePath << " to staging area.\n";
    } else {
        std::cout << filePath << " is already up-to-date in the staging area.\n";
    }
}

// Function to handle adding all files or specific files
void addFiles(const std::vector<std::string> &filePaths) {
    if (filePaths.size() == 1 && filePaths[0] == ".") {
        // Add all files in the current directory (recursive)
        for (const auto &entry : std::filesystem::recursive_directory_iterator(".")) {
            if (entry.is_regular_file() && entry.path().string().find(".mygit") == std::string::npos) {
                addFileToIndex(entry.path().string());
            }
        }
    } else {
        // Add specific files
        for (const auto &filePath : filePaths) {
            addFileToIndex(filePath);
        }
    }
}

// ./mygit commit, ./mygit commit -m "type commit message here"
// Compute SHA-1 hash of a string
std::string commit_computeSHA1(const std::string& content) {
    unsigned char hash[SHA_DIGEST_LENGTH];
    SHA1(reinterpret_cast<const unsigned char*>(content.c_str()), content.size(), hash);

    std::ostringstream hashStr;
    for (int i = 0; i < SHA_DIGEST_LENGTH; ++i) {
        hashStr << std::hex << std::setw(2) << std::setfill('0') << (int)hash[i];
    }
    return hashStr.str();
}

// Read the contents of the index and create a tree object
std::string writeTreeFromIndex() {
    std::ifstream indexFile(".mygit/index");
    if (!indexFile) {
        std::cerr << "Error: Unable to open index file\n";
        return "";
    }

    std::ostringstream treeContents;
    std::string line;
    while (std::getline(indexFile, line)) {
        std::istringstream iss(line);
        std::string filePath, sha1;
        iss >> filePath >> sha1;
        treeContents << "100644 blob " << sha1 << " " << filePath << "\n";
    }

    std::string treeData = treeContents.str();
    std::string treeSha = commit_computeSHA1(treeData);

    std::string treeDir = ".mygit/objects/" + treeSha.substr(0, 2);
    std::filesystem::create_directories(treeDir);
    std::ofstream treeFile(treeDir + "/" + treeSha.substr(2), std::ios::binary);
    treeFile << treeData;
    treeFile.close();

    return treeSha;
}

// Create a commit object and store it
std::string createCommit(const std::string& treeSha, const std::string& message) {
    std::string parentSha;

    // Read the latest commit SHA from HEAD if it exists
    std::ifstream headFile(".mygit/HEAD");
    if (headFile) {
        std::getline(headFile, parentSha);
    }

    // Prepare commit metadata
    std::ostringstream commitContents;
    commitContents << "tree " << treeSha << "\n";
    if (!parentSha.empty()) {
        commitContents << "parent " << parentSha << "\n";
    }
    commitContents << "author User <user@example.com> " << std::time(nullptr) << " +0000\n";
    commitContents << "committer User <user@example.com> " << std::time(nullptr) << " +0000\n\n";
    commitContents << message << "\n";

    std::string commitData = commitContents.str();
    std::string commitSha = commit_computeSHA1(commitData);

    // Write commit object to .mygit/objects
    std::string commitDir = ".mygit/objects/" + commitSha.substr(0, 2);
    std::filesystem::create_directories(commitDir);
    std::ofstream commitFile(commitDir + "/" + commitSha.substr(2), std::ios::binary);
    commitFile << commitData;
    commitFile.close();

    // Update HEAD to point to this commit
    std::ofstream headOutFile(".mygit/HEAD", std::ios::trunc);
    headOutFile << commitSha;
    headOutFile.close();

    std::cout << "Commit created with SHA-1: " << commitSha << "\n";
    return commitSha;
}

// ./mygit log
// Class to represent a commit object
class Commit {
public:
    std::string commitSHA;
    std::string parentSHA;
    std::string message;
    std::string timestamp;
    std::string committer;

    Commit(const std::string& sha, const std::string& parent, const std::string& msg, const std::string& ts, const std::string& committerName)
        : commitSHA(sha), parentSHA(parent), message(msg), timestamp(ts), committer(committerName) {}
};

// Utility function to check if a string starts with a given prefix
bool startsWith(const std::string& str, const std::string& prefix) {
    return str.compare(0, prefix.size(), prefix) == 0;
}

// Function to parse a commit file and extract its metadata
Commit parseCommitFile(const std::string& commitSHA) {
    std::string commitFilePath = ".mygit/objects/" + commitSHA.substr(0, 2) + "/" + commitSHA.substr(2);
    std::ifstream file(commitFilePath);
    std::string line, parentSHA, message, timestamp, committer;

    if (!file.is_open()) {
        std::cerr << "Error: Unable to open commit file: " << commitFilePath << "\n";
        return Commit(commitSHA, "", "Unknown commit", "", "");
    }

    while (std::getline(file, line)) {
        if (startsWith(line, "parent ")) {
            parentSHA = line.substr(7);
        } else if (startsWith(line, "committer ")) {
            std::istringstream iss(line);
            std::string temp;
            iss >> temp >> committer; // Skip 'committer' keyword and get committer name
            std::getline(iss, timestamp); // The rest is timestamp
        } else if (line.empty()) {
            std::getline(file, message); // The next line is the message
            break;
        }
    }

    return Commit(commitSHA, parentSHA, message, timestamp, committer);
}

// Function to get the latest commit SHA from HEAD
std::string getLatestCommitSHA() {
    std::ifstream headFile(".mygit/HEAD");
    std::string refOrSha;

    if (headFile.is_open() && std::getline(headFile, refOrSha)) {
        if (startsWith(refOrSha, "ref: ")) {
            std::string refPath = ".mygit/" + refOrSha.substr(5); // Remove "ref: " and get path
            std::ifstream refFile(refPath);
            if (refFile.is_open()) {
                std::getline(refFile, refOrSha); // This will be the latest commit SHA
                refFile.close();
            }
        }
        headFile.close();
    } else {
        std::cerr << "Error: Unable to read .mygit/HEAD\n";
    }

    return refOrSha;
}

// Function to load the commit history by following parent pointers
std::vector<Commit> loadCommitHistory() {
    std::vector<Commit> commits;
    std::string currentSHA = getLatestCommitSHA();

    if (currentSHA.empty()) {
        std::cerr << "Error: No commit history found.\n";
        return commits;
    }

    while (!currentSHA.empty()) {
        Commit commit = parseCommitFile(currentSHA);
        commits.push_back(commit);
        currentSHA = commit.parentSHA; // Follow parent commits
    }

    return commits;
}

// Function to display the commit history in reverse chronological order
void displayLog(const std::vector<Commit>& commits) {
    for (const auto& commit : commits) {
        std::cout << "Commit SHA: " << commit.commitSHA << "\n";
        if (!commit.parentSHA.empty()) {
            std::cout << "Parent SHA: " << commit.parentSHA << "\n";
        }
        std::cout << "Message: " << commit.message << "\n";
        std::cout << "Timestamp: " << commit.timestamp << "\n";
        std::cout << "Committer: " << commit.committer << "\n";
        std::cout << "----------------------------------------\n";
    }
}

// ./mygit checkout <SHA>
// Utility function to check if a string starts with a given prefix
bool checkout_startsWith(const std::string &str, const std::string &prefix) {
    return str.compare(0, prefix.size(), prefix) == 0;
}

// Function to read the contents of a file into a string
std::string readFile(const std::string &filePath) {
    std::ifstream file(filePath, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "Error: Unable to open file " << filePath << "\n";
        return "";
    }

    std::ostringstream ss;
    ss << file.rdbuf();
    return ss.str();
}

// Function to restore a blob (file) from its SHA-1 content
void restoreBlob(const std::string &blobSha, const std::string &filePath, std::set<std::string>& trackedFiles) {
    std::string blobFilePath = ".mygit/objects/" + blobSha.substr(0, 2) + "/" + blobSha.substr(2);
    std::string fileContent = readFile(blobFilePath);

    if (fileContent.empty()) {
        std::cerr << "Error: Blob content is empty or could not be read for file " << filePath << "\n";
        return;
    }

    // Track this file as part of the current checkout
    trackedFiles.insert(filePath);

    // Write the blob content to the file in the working directory
    std::ofstream outFile(filePath, std::ios::binary);
    if (!outFile.is_open()) {
        std::cerr << "Error: Unable to write file " << filePath << "\n";
        return;
    }

    outFile << fileContent;
    outFile.close();
}

// Function to parse and restore a tree object
void restoreTree(const std::string &treeSha, std::set<std::string>& trackedFiles) {
    std::string treeFilePath = ".mygit/objects/" + treeSha.substr(0, 2) + "/" + treeSha.substr(2);
    std::ifstream treeFile(treeFilePath);

    if (!treeFile.is_open()) {
        std::cerr << "Error: Unable to open tree object " << treeFilePath << "\n";
        return;
    }

    std::string line;
    while (std::getline(treeFile, line)) {
        std::istringstream iss(line);
        std::string mode, type, sha, filePath;
        iss >> mode >> type >> sha >> filePath;

        if (type == "blob") {
            restoreBlob(sha, filePath, trackedFiles); // Restore files (blobs)
        } else if (type == "tree") {
            fs::create_directories(filePath); // Ensure the directory exists
            restoreTree(sha, trackedFiles); // Recursively restore directories (trees)
        }
    }
}

// Function to parse a commit and restore its associated tree object
void checkoutCommit(const std::string &commitSha, std::set<std::string>& trackedFiles) {
    std::string commitFilePath = ".mygit/objects/" + commitSha.substr(0, 2) + "/" + commitSha.substr(2);
    std::ifstream commitFile(commitFilePath);

    if (!commitFile.is_open()) {
        std::cerr << "Error: Unable to open commit object " << commitFilePath << "\n";
        return;
    }

    std::string line, treeSha;
    while (std::getline(commitFile, line)) {
        if (checkout_startsWith(line, "tree ")) {
            treeSha = line.substr(5); // Extract the tree SHA from the commit object
            break;
        }
    }

    if (!treeSha.empty()) {
        restoreTree(treeSha, trackedFiles); // Restore the tree (files and directories) from the tree object
    } else {
        std::cerr << "Error: No tree object found in the commit\n";
    }
}

// Backup untracked files in the working directory to avoid losing them
void backupUntrackedFiles(const std::set<std::string>& trackedFiles) {
    for (const auto& file : fs::recursive_directory_iterator(".")) {
        if (fs::is_regular_file(file.path()) && trackedFiles.find(file.path().string()) == trackedFiles.end()) {
            std::string backupPath = file.path().string() + ".bak";
            std::cout << "Backing up untracked file: " << file.path().string() << " to " << backupPath << "\n";
            fs::copy_file(file.path(), backupPath, fs::copy_options::overwrite_existing);
        }
    }
}

int main(int argc, char *argv[]){
    if(argc == 2 && string(argv[1]) == "init"){
        cout << "init";
        init();
    }

    else if((argc == 3 || argc == 4) && string(argv[1]) == "hash-object"){
        if (argc < 3 || (argc == 4 && string(argv[2]) != "-w")) {
        cerr << "Usage: ./mygit hash-object [-w] <file_path>\n";
        return 1;
        }

        string filePath = argv[argc - 1];
        string sha1Hash = computeSHA1(filePath);
        if (sha1Hash.empty()) {
            return 1;
        }

        cout << "SHA-1 hash: " << sha1Hash << "\n";

        if (argc == 4 && string(argv[2]) == "-w") {
            writeBlob(filePath, sha1Hash);
        }

        return 0;
    }

    else if(argc == 4 && string(argv[1]) == "cat-file"){
        if (argc < 2) {
            std::cerr << "Usage: ./mygit <command> [options]" << std::endl;
            return 1;
        }

        std::string command = argv[1];
        if (command == "write-tree") {
            cat_writeTree();
        } else if (command == "cat-file") {
            if (argc != 4) {
                std::cerr << "Usage: ./mygit cat-file <flag> <file_sha>" << std::endl;
                return 1;
            }
            std::string flag = argv[2];
            std::string sha = argv[3];
            catFile(flag, sha);
        } else {
            std::cerr << "Unknown command: " << command << std::endl;
        }

        return 0;
    }

    else if(argc == 2 && string(argv[1]) == "write-tree"){
        writeTree();
        return 0;
    }

    else if ((argc == 3 || argc == 4) && string(argv[1]) == "ls-tree"){
        if (argc < 3 || argc > 4) {
        std::cerr << "Usage: ./mygit ls-tree [--name-only] <tree_sha>\n";
        return 1;
        }

        bool nameOnly = false;
        std::string treeSha;

        if (argc == 4 && std::string(argv[1]) == "ls-tree" && std::string(argv[2]) == "--name-only") {
            nameOnly = true;
            treeSha = argv[3];
        } else if (argc == 3 && std::string(argv[1]) == "ls-tree") {
            treeSha = argv[2];
        } else {
            std::cerr << "Error: Invalid arguments.\n";
            return 1;
        }

        listTree(treeSha, nameOnly);
        return 0;
    }

    else if((argc == 3 || argc == 4) && string(argv[1]) == "add"){
        if (argc < 3 || std::string(argv[1]) != "add") {
        std::cerr << "Usage: ./mygit add <file1> <file2> ... | .\n";
        return 1;
        }

        if (!std::filesystem::exists(".mygit")) {
            std::cerr << "Error: .mygit repository not initialized. Run './mygit init' first.\n";
            return 1;
        }

        std::vector<std::string> filePaths;
        for (int i = 2; i < argc; ++i) {
            filePaths.push_back(argv[i]);
        }

        addFiles(filePaths);
        std::cout << "Files added to staging area.\n";
        return 0;
    }

    else if((argc == 2 || argc == 4) && string(argv[1]) == "commit"){
        std::string message = "Default commit message";
        if (argc == 4 && string(argv[2]) == "-m") {
            message = argv[3];
        } else if (argc != 2) {
            std::cerr << "Usage: ./mygit commit -m \"Commit message\"\n";
            return 1;
        }

        // Step 1: Write the tree object from index
        std::string treeSha = writeTreeFromIndex();
        if (treeSha.empty()) {
            std::cerr << "Error: Failed to create tree object from index.\n";
            return 1;
        }

        // Step 2: Create the commit object
        createCommit(treeSha, message);
        return 0;
    }

    else if(argc == 2 && string(argv[1]) == "log"){
        // Load commit history from .mygit/objects directory
        std::vector<Commit> commits = loadCommitHistory();
        
        // Display the commit history in reverse chronological order
        displayLog(commits);
        
        return 0;
    }

    else if(argc == 3 && string(argv[1]) == "checkout"){
        if (argc != 3) {
        std::cerr << "Usage: ./mygit checkout <commit_sha>\n";
        return 1;
        }

        std::string commitSha = argv[1];

        // Ensure .mygit exists
        if (!fs::exists(".mygit")) {
            std::cerr << "Error: .mygit repository not initialized.\n";
            return 1;
        }

        // Set to keep track of files that are part of the current checkout
        std::set<std::string> trackedFiles;

        // Restore the working directory to the state of the given commit
        checkoutCommit(commitSha, trackedFiles);

        // Backup any untracked files to avoid data loss
        backupUntrackedFiles(trackedFiles);

        std::cout << "Checkout complete. Untracked files have been backed up.\n";
        return 0;
    }

    else{
        cout << "Enter a valid command" << "\n";
    }
}