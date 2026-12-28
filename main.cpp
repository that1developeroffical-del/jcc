// main.cpp
#include "parser.hpp"
#include "code_generator.hpp"
#include <utility>
#include <fstream>
#include <cstdlib>
#include <cstdio>
#include <filesystem>

#ifdef _WIN32
	#include <process.h>
	#define GETPID() _getpid()
#else
	#include <unistd.h>
	#define GETPID() getpid()
#endif

std::string FindLinker() {
	for (const char* Candidate : {"clang", "cc", "gcc"}) {
		std::string Command{std::string(Candidate) + " --version > /dev/null 2>&1"};
		#ifdef _WIN32
			Command = std::string(Candidate) + " --version > NUL 2>&1";
		#endif
		if (std::system(Command.c_str()) == 0) return Candidate;
	}
	return "[no return]";
}

std::string GetTemporaryDirectory() {
	#ifdef _WIN32
		const char* Temporary{std::getenv("TEMP")};
		if (!Temporary) Temporary = std::getenv("TMP");
		if (!Temporary) Temporary = ".";
		return Temporary;
	#else
		return "/tmp";
	#endif
}

class ModuleLoader {
public:
	std::string SearchPath{};
	std::set<std::string> Loaded{};
	std::map<std::string, std::vector<std::string>> GenericInstantiations{};
	std::map<std::string, std::string> GenericBaseNames{};
	std::vector<std::unique_ptr<ASTNode>> Program{};
	size_t MainCount{0};
	
	std::string ReadFile(const std::string& Path) {
		std::ifstream Input(Path);
		if (!Input) return "[no return]";
		std::stringstream Buffer{};
		Buffer << Input.rdbuf();
		return Buffer.str();
	}

	static std::string Mangle(const std::string& Module, const std::string& Name) {
		return Module + "_" + Name;
	}

	void LoadModule(const std::string& ModuleName) {
		if (Loaded.count(ModuleName)) return;
		Loaded.insert(ModuleName);

		std::string Path{SearchPath + "/" + ModuleName + ".jcm"};
		std::string Source{ReadFile(Path)};
		if (Source == "[no return]") {
			throw std::runtime_error("cannot find module '" + ModuleName + "' at " + Path);
		}

		Lexer SomeLexer(Source);
		Parser SomeParser(SomeLexer);
		auto ModuleProgram{SomeParser.ParseProgram(true)};
		for (auto& [Name, Arguments] : SomeParser.GenericInstantiations) {
			GenericInstantiations[Name] = Arguments;
		}
		for (auto& [Name, Base] : SomeParser.GenericBaseNames) {
			GenericBaseNames[Name] = Base;
		}

		for (auto& Node : ModuleProgram) {
			if (auto* Import{dynamic_cast<ImportNode*>(Node.get())}) {
				LoadModule(Import->ModuleName);
			}
		}

		for (auto& Node : ModuleProgram) {
			if (dynamic_cast<ImportNode*>(Node.get())) continue;
			if (dynamic_cast<ModuleNode*>(Node.get())) continue;

			if (auto* Namespace{dynamic_cast<NamespaceNode*>(Node.get())}) {
				for (auto& Inner : Namespace->Body) {
					std::string ExportedName{};
					bool IsExported{false};
					if (auto* Function{dynamic_cast<FunctionNode*>(Inner.get())}) {
						IsExported = Function->IsExported;
						ExportedName = Function->Name;
					} else if (auto* Variable{dynamic_cast<VariableDeclarationNode*>(Inner.get())}) {
						IsExported = Variable->IsExported;
						ExportedName = Variable->VariableName;
					} else if (auto* Class{dynamic_cast<ClassNode*>(Inner.get())}) {
						IsExported = Class->IsExported;
						ExportedName = Class->Name;
					} else if (auto* Structure{dynamic_cast<StructNode*>(Inner.get())}) {
						IsExported = Structure->IsExported;
						ExportedName = Structure->Name;
					} else if (auto* IdT{dynamic_cast<IdTNode*>(Inner.get())}) {
						IsExported = IdT->IsExported;
						ExportedName = IdT->Name;
					} else if (auto* Define{dynamic_cast<DefineNode*>(Inner.get())}) {
						IsExported = Define->IsExported;
						ExportedName = Define->IdTName;
					}

					if (!IsExported) continue;
					std::string Qualified{Namespace->Name + "@" + ExportedName};
					std::string Mangled{Mangle(ModuleName, Namespace->Name + "_" + ExportedName)};
					ImportedSymbols[Qualified] = Mangled;
				}
				Program.push_back(std::move(Node));
				continue;
			}

			std::string ExportedName{};
			bool IsExported{false};
			bool IsGeneric{false};
			if (auto* Function{dynamic_cast<FunctionNode*>(Node.get())}) {
				IsExported = Function->IsExported;
				if (!Function->TypeParameters.empty() || !Function->ValueParameters.empty()) {
					IsGeneric = true;
				}
				ExportedName = Function->Name;
			} else if (auto* Variable{dynamic_cast<VariableDeclarationNode*>(Node.get())}) {
				IsExported = Variable->IsExported;
				ExportedName = Variable->VariableName;
			} else if (auto* Class{dynamic_cast<ClassNode*>(Node.get())}) {
				IsExported = Class->IsExported;
				if (!Class->TypeParameters.empty() || !Class->ValueParameters.empty()) {
					IsGeneric = true;
				}
				ExportedName = Class->Name;
			} else if (auto* Structure{dynamic_cast<StructNode*>(Node.get())}) {
				IsExported = Structure->IsExported;
				if (!Structure->TypeParameters.empty() || !Structure->ValueParameters.empty()) {
					IsGeneric = true;
				}
				ExportedName = Structure->Name;
			} else if (auto* IdT{dynamic_cast<IdTNode*>(Node.get())}) {
				IsExported = IdT->IsExported;
				ExportedName = IdT->Name;
			} else if (auto* Define{dynamic_cast<DefineNode*>(Node.get())}) {
				IsExported = Define->IsExported;
				ExportedName = Define->IdTName;
			}
			if (!IsExported) continue;

			std::string Mangled{IsGeneric ? ExportedName : Mangle(ModuleName, ExportedName)};
			ImportedSymbols[ExportedName] = Mangled;
			
			if (auto* Function{dynamic_cast<FunctionNode*>(Node.get())}) {
				Function->Name = Mangle(ModuleName, Function->Name);
			} else if (auto* Variable{dynamic_cast<VariableDeclarationNode*>(Node.get())}) {
				Variable->VariableName = Mangle(ModuleName, Variable->VariableName);
			} else if (auto* Class{dynamic_cast<ClassNode*>(Node.get())}) {
				if (!Class->TypeParameters.empty() || !Class->ValueParameters.empty()) {
					IsExported = Class->IsExported;
				} else {
					Class->Name = Mangle(ModuleName, Class->Name);
				}
			} else if (auto* Structure{dynamic_cast<StructNode*>(Node.get())}) {
				if (!Structure->TypeParameters.empty() || !Structure->ValueParameters.empty()) {
					IsExported = Structure->IsExported;
				} else {
					Structure->Name = Mangle(ModuleName, Class->Name);
				}
			} else if (auto* IdT{dynamic_cast<IdTNode*>(Node.get())}) {
				IdT->Name = Mangle(ModuleName, IdT->Name);
			} else if (auto* Define{dynamic_cast<DefineNode*>(Node.get())}) {
				Define->IdTName = Mangle(ModuleName, Define->IdTName);
			}

			Program.push_back(std::move(Node));
		}
	}

	void LoadRoot(const std::string& RootFile) {
		std::string Source{ReadFile(RootFile)};
		if (Source == "[no return]") {
			throw std::runtime_error("cannot open " + RootFile);
		}

		Lexer SomeLexer(Source);
		Parser SomeParser(SomeLexer);
		auto RootProgram{SomeParser.ParseProgram(false)};
		for (auto& [Name, Arguments] : SomeParser.GenericInstantiations) {
			GenericInstantiations[Name] = Arguments;
		}
		for (auto& [Name, Base] : SomeParser.GenericBaseNames) {
			GenericBaseNames[Name] = Base;
		}

		for (auto& Node : RootProgram) {
			if (auto* Import{dynamic_cast<ImportNode*>(Node.get())}) {
				LoadModule(Import->ModuleName);
			}
		}

		for (auto& Node : RootProgram) {
			if (dynamic_cast<ImportNode*>(Node.get())) continue;
			if (dynamic_cast<ModuleNode*>(Node.get())) continue;
			if (auto* Function{dynamic_cast<FunctionNode*>(Node.get())}) {
				if (Function->Name == "main") MainCount++;
			}
			Program.push_back(std::move(Node));
		}

		if (MainCount == 0) {
			throw std::runtime_error("no 'main' function found in " + RootFile);
		} else if (MainCount > 1) {
			throw std::runtime_error("multiple 'main' functions found");
		}
	}
};

int main(int argc, char** argv) {
	if (argc < 2) {
		std::cerr << "usage: jxcc <source.jc> [-o output] [--emit-ir] [--runtime <path>] [--enable-contracts] [--import-stdfn] [--import-inline-ir] [--freestanding] [--module-path <dir>]\n";
		return 1;
	}

	if (std::string_view(argv[1]) == "--version") {
		std::cout << "jc2y v0.5.3.3 alpha" << std::endl;
		return 0;
	}

	std::string InputFile{argv[1]};
	std::string OutputFile{"a.out"};
	std::string RuntimePath{"jinx_runtime.c"};
	std::string ModulePath{std::filesystem::path(InputFile).parent_path().string()};
	std::string TargetTriple{};
	std::string LinkerScript{};
	std::string BootFile{};
	if (ModulePath.empty()) ModulePath = ".";
	for (int I{2}; I < argc; ++I) {
		std::string Argument{argv[I]};
		if (Argument == "-o" && I + 1 < argc) {
			OutputFile = argv[++I];
		} else if (Argument == "--emit-ir") {
			EmitIR = true;
		} else if (Argument == "--runtime" && I + 1 < argc) {
			RuntimePath = argv[++I];
		} else if (Argument == "--enable-contracts") {
			EnableContracts = true;
		} else if (Argument == "--import-stdfn") {
			ImportStdFn = true;
		} else if (Argument == "--module-path" && I + 1 < argc) {
			ModulePath = argv[++I];
		} else if (Argument == "--freestanding") {
			Freestanding = true;
		} else if (Argument == "--import-inline-ir") {
			ImportInlineIR = true;
		} else if (Argument == "--target" && I + 1 < argc) {
			TargetTriple = argv[++I];
		} else if (Argument == "--linker-script" && I + 1 < argc) {
			LinkerScript = argv[++I];
		} else if (Argument == "--boot" && I + 1 < argc) {
			BootFile = argv[++I];
		}
	}

	ModuleLoader Loader{};
	Loader.SearchPath = ModulePath;

	std::string IR{};
	try {
		Loader.LoadRoot(InputFile);

		llvm::LLVMContext Context{};
		CodeGenerator Generator(Context);
		Generator.ContractsEnabled = EnableContracts;
		Generator.GenericInstantiations = Loader.GenericInstantiations;
		Generator.GenericBaseNames = Loader.GenericBaseNames;
		if (ImportStdFn) Generator.DeclareStdFn();

		for (auto& Node : Loader.Program) {
			Generator.Generate(Node.get());
		}

		if (!Generator.Verify()) {
			std::cerr << "error: IR verification failed\n";
			return 1;
		}

		if (EmitIR) {
			Generator.PrintIR();
			return 0;
		}

		std::stringstream IRStream{};
		Generator.PrintIR(IRStream);
		IR = IRStream.str();
	} catch (const std::exception& E) {
		std::cerr << "error: " << E.what() << "\n";
		return 1;
	}

	std::string Linker{FindLinker()};
	if (Linker == "[no return]") {
		std::cerr << "error: no suitable linker found (tried clang, cc, gcc)\n";
		return 1;
	}

	std::string TemporaryIR{GetTemporaryDirectory() + "/jcc_" + std::to_string(GETPID()) + ".ll"};
	{
		std::ofstream Out(TemporaryIR);
		if (!Out) {
			std::cerr << "error: could not write temporary file " << TemporaryIR << "\n";
			return 1;
		}
		Out << IR;
	}

	std::string Command{};
	
	if (Freestanding) {
		Command = Linker + " -O3 -ffreestanding -nostdlib -mgeneral-regs-only -mno-unaligned-access";
		if (!TargetTriple.empty()) Command += " --target=" + TargetTriple + " -fuse-ld=lld";
		if (!LinkerScript.empty()) Command += " -Wl,-T," + LinkerScript;
		if (!BootFile.empty()) Command += " " + BootFile;
		Command += " " + TemporaryIR + " -o " + OutputFile;
	} else {
		Command = Linker + " " + TemporaryIR + " " + RuntimePath + " -o " + OutputFile + " -O3 -flto";
	}
	int Result{std::system(Command.c_str())};
	std::remove(TemporaryIR.c_str());

	if (Result != 0) {
		std::cerr << "error: linking failed\n";
		return 1;
	}

	return 0;
}