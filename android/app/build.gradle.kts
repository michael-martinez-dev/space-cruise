plugins { id("com.android.application") }
android {
 namespace = "dev.michaelmartinez.spacecruise"
 compileSdk = 36
 ndkVersion = "27.0.12077973"
 defaultConfig {
  applicationId = "dev.michaelmartinez.spacecruise"
  minSdk = 24
  targetSdk = 36
  versionCode = 20001
  versionName = "0.2.0-rc1"
  resValue("string", "app_name", "Space Cruise")
  ndk { abiFilters += "arm64-v8a" }
  externalNativeBuild { cmake {
   arguments += listOf("-DBUILD_TESTING=OFF", "-DSC_ANDROID_PROBE=${if (project.hasProperty("probe")) "ON" else "OFF"}", "-DANDROID_STL=c++_shared", "-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON")
  } }
 }
 sourceSets["main"].assets.srcDir("../../static")
 sourceSets["main"].assets.srcDir("src/main/assets")
 externalNativeBuild { cmake { path = file("../../CMakeLists.txt"); version = "3.31.6" } }
 signingConfigs {
  create("candidate") {
   val key = System.getenv("SC_KEYSTORE")
   if (key != null) {
    storeFile = file(key)
    storePassword = System.getenv("SC_STORE_PASSWORD")
    keyAlias = System.getenv("SC_KEY_ALIAS")
    keyPassword = System.getenv("SC_KEY_PASSWORD")
   }
  }
 }
 buildTypes {
  debug {
   if (project.hasProperty("testPackageSuffix")) {
    applicationIdSuffix = project.property("testPackageSuffix") as String
    versionNameSuffix = "-speed42"
    resValue("string", "app_name", "Space Cruise 42")
   }
  }
  release { isMinifyEnabled = false; signingConfig = signingConfigs.getByName("candidate") }
 }
}
tasks.register("checkReleaseSigning") {
 doLast {
  listOf("SC_KEYSTORE", "SC_STORE_PASSWORD", "SC_KEY_ALIAS", "SC_KEY_PASSWORD").forEach {
   require(!System.getenv(it).isNullOrBlank()) { "Release signing environment missing: $it" }
  }
 }
}
tasks.matching { it.name == "validateSigningRelease" || it.name == "preReleaseBuild" }.configureEach { dependsOn("checkReleaseSigning") }
