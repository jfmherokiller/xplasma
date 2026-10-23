// SPDX-License-Identifier: GPL-3.0-or-later
// The release job on Jenkins: ci/release.sh -- build, test where a test
// host is set (XPLASMA_TEST_HOST), package, and publish (ci/publish.sh),
// which only does anything when project.ini's Version is newer than the
// download site's. Publishing signs in with the Jenkins credential
// `wisp-app-password` (Secret text): an app password of the site's account.
//
// Triggered by Tangled's push webhook through the Generic Webhook Trigger
// plugin, whose variables are `after` (the commit pushed) and `ref`; built
// is exactly `after`, or trunk's head when started by hand. Only a release
// is built: a push whose project.ini Version isn't newer than the site's
// stops after the check (FORCE, by hand, builds anyway -- and publishes
// nothing, the release being out).
//
// The SDK (host Qts, sysroots, downloads: the long first build) is kept in
// JENKINS_HOME, outside the workspace, so it's built once per machine and
// survives a wiped workspace. The workspace's build/ trees are kept too.
pipeline {
    agent any
    options {
        // A newer push stops an older build: only the newest is worth having.
        disableConcurrentBuilds(abortPrevious: true)
        // (The first build makes the SDK: about an hour on a 4-core laptop.)
        timeout(time: 4, unit: 'HOURS')
        buildDiscarder(logRotator(numToKeepStr: '50', artifactNumToKeepStr: '10'))
    }
    parameters {
        booleanParam(name: 'FORCE', defaultValue: false, description: 'Build even if project.ini\'s Version is already released')
    }
    environment {
        XPLASMA_SDK_HOME = "${env.JENKINS_HOME}/caches/xplasma-sdk"
        // (FreeBSD's services start with only the base system's PATH; LLVM,
        // CMake and Ninja are packages, in /usr/local/bin.)
        PATH = "/usr/local/bin:/usr/local/sbin:${env.PATH}"
        PUBLISH = '1'
        WISPCTL_APP_PASSWORD = credentials('wisp-app-password')
    }
    stages {
        stage('Commit') {
            steps {
                sh '''
                    if [ -n "${after:-}" ]; then
                        git fetch -q origin "$after"
                        git checkout -q --detach "$after"
                    fi
                    git log -1 --format='commit %H: %s'
                '''
            }
        }
        stage('Release check') {
            steps {
                // ("new": project.ini's Version is newer than the site's;
                // "out": it's released already, so there's nothing to build.)
                sh 'cmake -DROOT="$PWD" -DOUT="$PWD/build/site" -DCHECK="$PWD/build/release.check" -P ci/site.cmake'
                script {
                    env.RELEASE = readFile('build/release.check').trim()
                }
            }
        }
        stage('Release') {
            when {
                anyOf {
                    environment name: 'RELEASE', value: 'new'
                    expression { params.FORCE }
                }
            }
            steps {
                sh 'ci/release.sh'
                archiveArtifacts artifacts: 'build/XPlasma-Setup-Linux-x64', fingerprint: true
            }
        }
    }
}
