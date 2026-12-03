import org.gradle.api.file.FileSystemOperations
import org.jetbrains.kotlin.gradle.dsl.JvmTarget
import java.util.Properties
import java.security.MessageDigest
import javax.inject.Inject

plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

// Torch runs on the device to turn the user's ROM into mk64.o2r, and it reads
// its extraction recipes off the filesystem. Ship them as APK assets; the
// launcher unpacks them into the app's external files directory on first run.
val repositoryRoot: File = rootProject.projectDir.parentFile

// Opt-in local build; paths stay on the user's machine, never in the repository.
// A pre-extracted archive skips extraction, while a ROM skips the file picker.
val personalRom = providers.gradleProperty("personalRom").orNull
val personalArchive = providers.gradleProperty("personalArchive").orNull
require(personalRom == null || personalArchive == null) {
    "Choose either -PpersonalRom or -PpersonalArchive, not both."
}
require((personalRom == null && personalArchive == null) ||
        System.getenv("GITHUB_ACTIONS") != "true") {
    "Personal game data must not be packaged by the public CI workflow."
}
val personalInput = (personalRom ?: personalArchive)?.let { rootProject.file(it) }
val personalAssetName = if (personalRom != null) "baserom.us.z64" else "mk64.o2r"
if (personalInput != null) {
    require(personalInput.isFile && personalInput.length() > 0) { "Personal game input does not exist: $personalInput" }
    if (personalRom != null) {
        val hash = MessageDigest.getInstance("SHA-1").digest(personalInput.readBytes())
            .joinToString("") { "%02x".format(it) }
        require(hash == "579c48e211ae952530ffc8738709f078d5dd215e") {
            "The personal ROM must be the supported Mario Kart 64 USA revision."
        }
    }
}

// Release signing: android/key.properties locally, the environment on CI.
// The file holds passwords, so it is gitignored and never read into the build
// output.
val keystoreProperties = Properties().apply {
    val file = rootProject.file("key.properties")
    if (file.isFile) file.inputStream().use { load(it) }
}

abstract class StageTorchAssets : DefaultTask() {
    @get:InputFile
    @get:PathSensitive(PathSensitivity.RELATIVE)
    abstract val configFile: RegularFileProperty

    @get:InputDirectory
    @get:PathSensitive(PathSensitivity.RELATIVE)
    abstract val recipes: DirectoryProperty

    @get:InputDirectory
    @get:PathSensitive(PathSensitivity.RELATIVE)
    abstract val metadata: DirectoryProperty

    @get:Optional
    @get:InputFile
    @get:PathSensitive(PathSensitivity.NONE)
    abstract val personalGameFile: RegularFileProperty

    @get:Input
    abstract val personalGameName: Property<String>

    @get:OutputDirectory
    abstract val outputDirectory: DirectoryProperty

    @get:Inject
    abstract val fileSystemOperations: FileSystemOperations

    @TaskAction
    fun stage() {
        fileSystemOperations.sync {
            into(outputDirectory)
            from(configFile)
            from(recipes) { into("yamls") }
            from(metadata) { into("meta") }
            if (personalGameFile.isPresent) {
                from(personalGameFile) { rename { personalGameName.get() } }
            }
        }
    }
}

androidComponents {
    onVariants { variant ->
        val task = tasks.register<StageTorchAssets>(
            "stage${variant.name.replaceFirstChar { it.uppercaseChar() }}TorchAssets"
        ) {
            configFile.fileValue(File(repositoryRoot, "config.yml"))
            recipes.fileValue(File(repositoryRoot, "yamls"))
            metadata.fileValue(File(repositoryRoot, "meta"))
            personalGameName.set(personalAssetName)
            if (personalInput != null) personalGameFile.fileValue(personalInput)
        }
        variant.sources.assets?.addGeneratedSourceDirectory(task, StageTorchAssets::outputDirectory)
    }
}

android {
    namespace = "com.izzy.kart"
    compileSdk = 36
    ndkVersion = "30.0.15729638"

    defaultConfig {
        applicationId = "com.jrmlabs.kartultimate"
        minSdk = 24
        targetSdk = 36
        versionCode = 31
        versionName = "2.0.24-assets-dev"

        ndk {
            abiFilters += listOf("arm64-v8a")
        }

        externalNativeBuild {
            cmake {
                arguments += listOf(
                    "-DANDROID_STL=c++_shared",
                    "-DUSE_OPENGLES=ON",
                    "-DSDL_SHARED=ON",
                    "-DSDL_STATIC=OFF",
                    "-DHAVE_LD_VERSION_SCRIPT=OFF"
                )
                targets += "Spaghettify"
            }
        }
    }

    signingConfigs {
        create("release") {
            val configuredStore = keystoreProperties.getProperty("storeFile")
            if (configuredStore != null) {
                // A relative path in key.properties reads against the file's own
                // directory, which is what someone editing it would expect.
                storeFile = rootProject.file(configuredStore)
                storePassword = keystoreProperties.getProperty("storePassword")
                keyAlias = keystoreProperties.getProperty("keyAlias")
                keyPassword = keystoreProperties.getProperty("keyPassword")
            } else {
                storeFile = file(System.getenv("KEYSTORE_FILE") ?: "release.keystore")
                storePassword = System.getenv("KEYSTORE_PASSWORD")
                keyAlias = System.getenv("KEY_ALIAS")
                keyPassword = System.getenv("KEY_PASSWORD")
            }
        }
    }

    buildTypes {
        debug {
            isJniDebuggable = true
            applicationIdSuffix = ".debug"
        }
        release {
            // The APK is almost entirely native code and assets, so shrinking
            // the tiny Kotlin layer buys nothing and only risks stripping the
            // classes the JNI bridge looks up by name.
            isMinifyEnabled = false
            signingConfig = signingConfigs.getByName("release")
            ndk {
                debugSymbolLevel = "SYMBOL_TABLE"
            }
        }
    }

    externalNativeBuild {
        cmake {
            path = File(repositoryRoot, "CMakeLists.txt")
            version = "3.30.3"
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    lint {
        abortOnError = false
    }
}

kotlin {
    compilerOptions {
        jvmTarget.set(JvmTarget.JVM_17)
    }
}

dependencies {
    implementation("androidx.core:core-ktx:1.13.1")
    implementation("androidx.activity:activity-ktx:1.9.3")
    implementation("androidx.constraintlayout:constraintlayout:2.1.4")
}
